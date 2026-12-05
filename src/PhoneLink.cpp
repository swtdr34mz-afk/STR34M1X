/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STR34M1X) */
#include "PhoneLink.h"
#include "BinaryData.h"
#include <cstdlib>
#include <algorithm>
#if JUCE_WINDOWS
 #include <winsock2.h>
 #include <ws2tcpip.h>
#else
 #include <sys/socket.h>
 #include <netinet/in.h>
 #include <arpa/inet.h>
 #include <unistd.h>
 #include <cerrno>
#endif

/* ------------------------------------------------------------------------------------ SHA-1 --- */
juce::String phoneLinkAcceptKey(const juce::String &clientKey)
{
    juce::String s = clientKey.trim() + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    std::string msg = s.toStdString();
    uint32_t h[5] = { 0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u };
    uint64_t bits = (uint64_t)msg.size() * 8u;
    msg.push_back((char)0x80);
    while (msg.size() % 64 != 56) msg.push_back(0);
    for (int i = 7; i >= 0; i--) msg.push_back((char)((bits >> (i * 8)) & 0xff));
    auto rol = [](uint32_t v, int n) { return (v << n) | (v >> (32 - n)); };
    for (size_t off = 0; off < msg.size(); off += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; i++)
            w[i] = ((uint32_t)(uint8_t)msg[off + (size_t)i * 4] << 24) | ((uint32_t)(uint8_t)msg[off + (size_t)i * 4 + 1] << 16)
                 | ((uint32_t)(uint8_t)msg[off + (size_t)i * 4 + 2] << 8) | (uint32_t)(uint8_t)msg[off + (size_t)i * 4 + 3];
        for (int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999u; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1u; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCu; }
            else { f = b ^ c ^ d; k = 0xCA62C1D6u; }
            uint32_t t = rol(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol(b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }
    uint8_t digest[20];
    for (int i = 0; i < 5; i++) for (int j = 0; j < 4; j++) digest[i * 4 + j] = (uint8_t)(h[i] >> (24 - j * 8));
    return juce::Base64::toBase64(digest, 20);
}

/* ---------------------------------------------------------------------------------- clients --- */
struct PhoneLink::Client
{
    std::unique_ptr<juce::StreamingSocket> socket;
    juce::MemoryBlock in, out;           /* what came; what waits to go (nothing is ever dropped: a gap is a click) */
    bool dead = false;
};

class PhoneLink::Acceptor : public juce::Thread
{
public:
    explicit Acceptor(PhoneLink &l) : juce::Thread("STR34M1X accept"), link(l) {}
    void run() override
    {
        while (!threadShouldExit()) {
            auto *s = link.listener ? link.listener->waitForNextConnection() : nullptr;
            if (s == nullptr) { if (threadShouldExit()) break; wait(50); continue; }
            if (link.pool == nullptr || link.pool->getNumJobs() >= 24) { delete s; continue; }   /* far too many at once */
            /* the holder owns the socket; if the job never runs (stop), the socket is closed with it */
            auto holder = std::make_shared<std::unique_ptr<juce::StreamingSocket>>(s);
            auto *l = &link;
            link.pool->addJob([l, holder] { if (l->accepting.load()) l->handleNew(std::move(*holder)); });
        }
    }
    PhoneLink &link;
};

class PhoneLink::Sender : public juce::Thread
{
public:
    explicit Sender(PhoneLink &l) : juce::Thread("STR34M1X send"), link(l) {}
    void run() override { while (!threadShouldExit()) { link.sendRound(); wait(8); } }
    PhoneLink &link;
};

PhoneLink::PhoneLink() = default;
PhoneLink::~PhoneLink() { stop(); }

bool PhoneLink::start()
{
    if (running()) return true;
    listener = std::make_unique<juce::StreamingSocket>();
    int p = 0;
    for (int tryPort = 18370; tryPort < 18400; tryPort++)
        if (listener->createListener(tryPort)) { p = tryPort; break; }
    if (p == 0) { listener.reset(); return false; }
    port.store(p);
    pool = std::make_unique<juce::ThreadPool>(juce::ThreadPoolOptions{}.withThreadName("STR34M1X conn").withNumberOfThreads(6));
    accepting.store(true);
    acceptor = std::make_unique<Acceptor>(*this);
    sender = std::make_unique<Sender>(*this);
    acceptor->startThread();
    sender->startThread();
    return true;
}

void PhoneLink::stop()
{
    if (acceptor) acceptor->signalThreadShouldExit();
    if (sender) sender->signalThreadShouldExit();
    if (listener) listener->close();                         /* (wakes the acceptor) */
    accepting.store(false);
    if (acceptor) acceptor->stopThread(3000);
    if (sender) sender->stopThread(3000);
    if (pool) pool->removeAllJobs(true, 4000);
    acceptor.reset(); sender.reset(); pool.reset();
    {
        std::lock_guard<std::mutex> g(clientLock);
        for (auto &c : clients) c->socket->close();
        clients.clear();
    }
    listener.reset();
    port.store(0); numClients.store(0); pushing.store(false);
}

/* ------------------------------------------------------------------------------- addresses --- */
static int rank(const juce::IPAddress &a)
{
    auto s = a.toString();
    if (s.startsWith("127.") || s.startsWith("169.254.") || s.startsWith("0.")) return 9;
    if (s.startsWith("192.168.") || s.startsWith("10.")) return 0;
    if (s.startsWith("172.")) { int b = s.fromFirstOccurrenceOf(".", false, false).getIntValue(); if (b >= 16 && b <= 31) return 0; }
    return 3;
}
/* the address of the network card the computer really uses (the one with the default route): a UDP socket is
   "connected" to an outside address - nothing is sent - and asked which own address it would use. Virtual cards
   (VirtualBox, VMware, Hyper-V, WSL, VPN) also have 192.168.x / 172.x addresses, but no route to the outside. */
static juce::String routedAddress()
{
    juce::String out;
   #if JUCE_WINDOWS
    WSADATA wsa; if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return out;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s != INVALID_SOCKET) {
   #else
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s >= 0) {
   #endif
        sockaddr_in to{}; to.sin_family = AF_INET; to.sin_port = htons(53);
        inet_pton(AF_INET, "8.8.8.8", &to.sin_addr);
        if (connect(s, (sockaddr *)&to, sizeof to) == 0) {
            sockaddr_in me{}; socklen_t len = sizeof me;
            char buf[INET_ADDRSTRLEN] = {};
            if (getsockname(s, (sockaddr *)&me, &len) == 0 && inet_ntop(AF_INET, &me.sin_addr, buf, sizeof buf)) out = buf;
        }
   #if JUCE_WINDOWS
        closesocket(s);
    }
    WSACleanup();
   #else
        close(s);
    }
   #endif
    return out;
}
juce::StringArray PhoneLink::addresses() const
{
    if (auto *fake = std::getenv("STR34M1X_ADDRESS")) return juce::StringArray(fake);   /* (the panel's pictures) */
    juce::Array<juce::IPAddress> all;
    juce::IPAddress::findAllAddresses(all, false);
    const auto routed = routedAddress();
    std::vector<std::pair<int, juce::String>> v;
    for (auto &a : all) {
        int r = rank(a);
        if (r >= 9) continue;
        if (a.toString() == routed) r = -1;                     /* the real network card first */
        v.push_back({ r, a.toString() });
    }
    std::stable_sort(v.begin(), v.end(), [](auto &x, auto &y) { return x.first < y.first; });   /* else the system's order */
    juce::StringArray out;
    for (auto &p : v) out.addIfNotAlreadyThere(p.second);
    return out;
}
juce::String PhoneLink::url(int i) const
{
    auto a = addresses();
    if (a.isEmpty() || !running()) return {};
    return "http://" + a[juce::jlimit(0, a.size() - 1, i)] + ":" + juce::String(getPort()) + "/";
}

/* ----------------------------------------------------------------------------- the audio side --- */
void PhoneLink::push(const float *l, const float *r, int n, double rate)
{
    if (!pushing.load(std::memory_order_relaxed)) return;
    int d = rate > 176000.0 ? 4 : rate > 88000.0 ? 2 : 1;
    if (d != decim) { decim = d; decimPos = 0; decimL = decimR = 0; }
    sendRate.store((int)std::lround(rate / d), std::memory_order_relaxed);
    int s1, n1, s2, n2;
    fifo.prepareToWrite(n / d + 1, s1, n1, s2, n2);
    int written = 0;
    auto put = [&](float a, float b) {
        int idx = written < n1 ? s1 + written : (written - n1 < n2 ? s2 + written - n1 : -1);
        if (idx < 0) return;
        ring[(size_t)idx * 2] = a; ring[(size_t)idx * 2 + 1] = b;
        written++;
    };
    for (int i = 0; i < n; i++) {
        if (d == 1) { put(l[i], r[i]); continue; }
        decimL += l[i]; decimR += r[i];
        if (++decimPos >= d) { put(decimL / (float)d, decimR / (float)d); decimPos = 0; decimL = decimR = 0; }
    }
    fifo.finishedWrite(written);
}
float PhoneLink::bufferedSeconds() const { return (float)fifo.getNumReady() / (float)juce::jmax(1, sendRate.load()); }

void PhoneLink::setStatus(const juce::String &json) { std::lock_guard<std::mutex> g(textLock); status = json; }
void PhoneLink::broadcast(const juce::String &json) { std::lock_guard<std::mutex> g(textLock); outbox.push_back(json); }
std::vector<juce::String> PhoneLink::takeCommands()
{
    std::lock_guard<std::mutex> g(textLock);
    std::vector<juce::String> v;
    v.swap(inbox);
    return v;
}

/* ------------------------------------------------------------------------- the network side --- */
/* written whole, never raising SIGPIPE when the phone has gone (that signal would take the whole DAW down) */
static bool writeAll(juce::StreamingSocket &s, const void *data, int n)
{
#if JUCE_WINDOWS
    return s.write(data, n) == n;
#else
    const int fd = s.getRawSocketHandle();
    if (fd < 0) return false;
    auto *p = (const char *)data;
    while (n > 0) {
       #if JUCE_LINUX || JUCE_BSD
        auto w = ::send(fd, p, (size_t)n, MSG_NOSIGNAL);
       #else
        auto w = ::send(fd, p, (size_t)n, 0);              /* (the Mac: SO_NOSIGPIPE is set on each socket) */
       #endif
        if (w < 0 && errno == EINTR) continue;
        if (w <= 0) return false;
        p += w; n -= (int)w;
    }
    return true;
#endif
}
/* as much of it as the socket takes now, without waiting (-1: gone) */
static int sendSome(juce::StreamingSocket &s, const void *data, int n)
{
#if JUCE_WINDOWS
    SOCKET fd = (SOCKET)s.getRawSocketHandle();
    u_long nb = 1; ioctlsocket(fd, FIONBIO, &nb);
    int w = ::send(fd, (const char *)data, n, 0);
    nb = 0; ioctlsocket(fd, FIONBIO, &nb);
    if (w == SOCKET_ERROR) return WSAGetLastError() == WSAEWOULDBLOCK ? 0 : -1;
    return w;
#else
    const int fd = s.getRawSocketHandle();
    if (fd < 0) return -1;
   #if JUCE_LINUX || JUCE_BSD
    auto w = ::send(fd, data, (size_t)n, MSG_NOSIGNAL | MSG_DONTWAIT);
   #else
    auto w = ::send(fd, data, (size_t)n, MSG_DONTWAIT);
   #endif
    if (w < 0) return (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) ? 0 : -1;
    return (int)w;
#endif
}
static void noSigPipe(juce::StreamingSocket &s)
{
#if JUCE_MAC || JUCE_IOS
    int one = 1;
    if (s.getRawSocketHandle() >= 0) setsockopt(s.getRawSocketHandle(), SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#else
    juce::ignoreUnused(s);
#endif
}

static juce::MemoryBlock frame(int opcode, const void *data, size_t n)
{
    juce::MemoryOutputStream o;
    o.writeByte((char)(0x80 | opcode));
    if (n < 126) o.writeByte((char)n);
    else if (n < 65536) { o.writeByte((char)126); o.writeByte((char)(n >> 8)); o.writeByte((char)(n & 0xff)); }
    else { o.writeByte((char)127); for (int i = 7; i >= 0; i--) o.writeByte((char)(((juce::uint64)n >> (i * 8)) & 0xff)); }
    o.write(data, n);
    return o.getMemoryBlock();
}

void PhoneLink::handleNew(std::unique_ptr<juce::StreamingSocket> s)
{
    noSigPipe(*s);
    /* the request: up to 8 kB, within 3 s */
    juce::MemoryBlock req;
    char buf[2048];
    auto t0 = juce::Time::getMillisecondCounter();
    while (req.getSize() < 8192 && juce::Time::getMillisecondCounter() - t0 < 4000 && accepting.load()) {
        if (s->waitUntilReady(true, 200) != 1) continue;
        int got = s->read(buf, (int)sizeof buf, false);
        if (got <= 0) return;
        req.append(buf, (size_t)got);
        if (req.toString().contains("\r\n\r\n")) break;
    }
    auto text = req.toString();
    auto lines = juce::StringArray::fromLines(text);
    if (lines.isEmpty()) return;
    auto path = lines[0].fromFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf(" ", false, false);
    juce::String key;
    bool upgrade = false;
    for (auto &l : lines) {
        auto name = l.upToFirstOccurrenceOf(":", false, false).trim().toLowerCase();
        auto val = l.fromFirstOccurrenceOf(":", false, false).trim();
        if (name == "sec-websocket-key") key = val;
        if (name == "upgrade" && val.equalsIgnoreCase("websocket")) upgrade = true;
    }
    if (path.startsWith("/ws") && upgrade && key.isNotEmpty()) {
        juce::String resp = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                            "Sec-WebSocket-Accept: " + phoneLinkAcceptKey(key) + "\r\n\r\n";
        if (!writeAll(*s, resp.toRawUTF8(), (int)resp.getNumBytesAsUTF8())) return;
        std::lock_guard<std::mutex> g(clientLock);
        if (!accepting.load() || clients.size() >= 8) { s->close(); return; }
        auto c = std::make_unique<Client>();
        c->socket = std::move(s);
        clients.push_back(std::move(c));
        numClients.store((int)clients.size());
        pushing.store(true);
        return;
    }
    juce::String head;
    juce::MemoryBlock body;
    if (path == "/" || path.startsWith("/?") || path == "/index.html") {
        body.append(BinaryData::phone_html, (size_t)BinaryData::phone_htmlSize);
        head = "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\n";
    } else {
        body.append("not here", 8);
        head = "HTTP/1.1 404 Not Found\r\nContent-Type: text/plain\r\n";
    }
    head += "Content-Length: " + juce::String((int)body.getSize()) + "\r\nConnection: close\r\n\r\n";
    writeAll(*s, head.toRawUTF8(), (int)head.getNumBytesAsUTF8());
    writeAll(*s, body.getData(), (int)body.getSize());
    s->close();
}

void PhoneLink::sendRound()
{
    /* the audio waiting in the FIFO, as 16-bit frames (a 4-byte header: the rate) */
    std::vector<juce::MemoryBlock> audio;
    {
        int ready = fifo.getNumReady();
        const bool any = numClients.load() > 0;
        while (ready > 0) {
            int take = juce::jmin(ready, 2048);
            int s1, n1, s2, n2;
            fifo.prepareToRead(take, s1, n1, s2, n2);
            if (any) {
                juce::MemoryOutputStream o;
                o.writeInt(sendRate.load());
                auto put = [&](int st, int cnt) {
                    for (int i = 0; i < cnt; i++)
                        for (int ch = 0; ch < 2; ch++) {
                            float v = juce::jlimit(-1.0f, 1.0f, ring[(size_t)(st + i) * 2 + (size_t)ch]);
                            o.writeShort((short)std::lround(v * 32767.0f));
                        }
                };
                put(s1, n1); put(s2, n2);
                audio.push_back(frame(2, o.getData(), o.getDataSize()));
            }
            fifo.finishedRead(n1 + n2);
            ready -= n1 + n2;
        }
    }
    std::vector<juce::MemoryBlock> texts;
    {
        std::lock_guard<std::mutex> g(textLock);
        static thread_local juce::uint32 lastStatus = 0;
        auto now = juce::Time::getMillisecondCounter();
        if (status.isNotEmpty() && now - lastStatus > 150) {
            lastStatus = now;
            texts.push_back(frame(1, status.toRawUTF8(), status.getNumBytesAsUTF8()));
        }
        for (auto &m : outbox) texts.push_back(frame(1, m.toRawUTF8(), m.getNumBytesAsUTF8()));
        outbox.clear();
    }
    std::lock_guard<std::mutex> g(clientLock);
    for (auto &c : clients) {
        auto &s = *c->socket;
        /* what the phone sent */
        while (!c->dead && s.waitUntilReady(true, 0) == 1) {
            char buf[1024];
            int got = s.read(buf, (int)sizeof buf, false);
            if (got <= 0) { c->dead = true; break; }
            c->in.append(buf, (size_t)got);
            if (c->in.getSize() > 65536) { c->dead = true; break; }
        }
        for (;;) {                                        /* the complete frames in it (masked, as phones send them) */
            auto *d = (const juce::uint8 *)c->in.getData();
            size_t have = c->in.getSize();
            if (have < 2) break;
            int op = d[0] & 0x0f;
            bool masked = (d[1] & 0x80) != 0;
            size_t len = d[1] & 0x7f, pos = 2;
            if (len == 126) { if (have < 4) break; len = ((size_t)d[2] << 8) | d[3]; pos = 4; }
            else if (len == 127) { c->dead = true; break; }
            if (masked) pos += 4;
            if (have < pos + len) break;
            juce::MemoryBlock payload(d + pos, len);
            if (masked) {
                auto *m = d + pos - 4;
                auto *p = (juce::uint8 *)payload.getData();
                for (size_t i = 0; i < len; i++) p[i] ^= m[i & 3];
            }
            c->in.removeSection(0, pos + len);
            if (op == 1) { std::lock_guard<std::mutex> tg(textLock); if (inbox.size() < 256) inbox.push_back(payload.toString()); }
            else if (op == 8) c->dead = true;
            else if (op == 9) { auto f = frame(10, payload.getData(), payload.getSize()); writeAll(s, f.getData(), (int)f.getSize()); }
        }
        if (c->dead) continue;
        /* what goes to it: queued, then as much as the socket takes; a phone more than 4 s behind is let go */
        for (auto &t : texts) c->out.append(t.getData(), t.getSize());
        for (auto &a : audio) c->out.append(a.getData(), a.getSize());
        if (c->out.getSize() > 4u * 1024u * 1024u) { c->dead = true; continue; }
        while (c->out.getSize() > 0) {
            int w = sendSome(s, c->out.getData(), (int)juce::jmin((size_t)65536, c->out.getSize()));
            if (w < 0) { c->dead = true; break; }
            if (w == 0) break;
            c->out.removeSection(0, (size_t)w);
        }
    }
    size_t before = clients.size();
    clients.erase(std::remove_if(clients.begin(), clients.end(), [](auto &c) { if (c->dead) c->socket->close(); return c->dead; }), clients.end());
    if (clients.size() != before) {
        numClients.store((int)clients.size());
        pushing.store(!clients.empty());
    }
}
