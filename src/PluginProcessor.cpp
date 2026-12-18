/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STR34M1X) */
#include "PluginProcessor.h"
#include "SwtdGesture.h"
#include "PluginEditor.h"
#include <cmath>

/* ------------------------------------------------------------------------------- parameters --- */
juce::String pkValueText(int i, float v)
{
    char t[40];
    pk_value_text(i, v, t, (int)sizeof t);
    return juce::String(t);
}
juce::String pkParamName(int i) { return juce::String(pk_param_info(i)->name); }
juce::String pkSongTime(double s)
{
    if (s < 0) s = 0;
    int m = (int)(s / 60.0);
    return juce::String(m) + ":" + juce::String(s - m * 60.0, 1).paddedLeft('0', 4);
}

/* the ids the host keeps in its automation (never to change) */
juce::String PkProcessor::paramId(int i)
{
    static const char *const ids[PK_NPARAM] = { "source", "mono", "platform", "speaker_sim", "level_match", "ref_trim", "bypass" };
    return ids[i];
}

static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < PK_NPARAM; i++) {
        const pk_param_t *d = pk_param_info(i);
        juce::ParameterID id{ PkProcessor::paramId(i), 1 };
        auto name = pkParamName(i);
        if (d->kind == PK_CHOICE) {
            juce::StringArray ch;
            for (int k = 0; k < d->count; k++) ch.add(d->choice[k]);
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, ch, (int)d->def));
        } else if (i == P_BYPASS) {
            layout.add(std::make_unique<juce::AudioParameterBool>(id, name, false));
        } else if (d->kind == PK_SWITCH) {
            layout.add(std::make_unique<juce::AudioParameterChoice>(id, name, juce::StringArray{ "OFF", "ON" }, d->def > 0.5f ? 1 : 0));
        } else {
            layout.add(std::make_unique<juce::AudioParameterFloat>(
                id, name, juce::NormalisableRange<float>(0.0f, 1.0f), d->def,
                juce::AudioParameterFloatAttributes().withStringFromValueFunction([i](float v, int) { return pkValueText(i, v); })));
        }
    }
    return layout;
}

PkProcessor::PkProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STR34M1X", createLayout())
{
    for (int i = 0; i < PK_NPARAM; i++) {
        params.push_back(apvts.getParameter(paramId(i)));
        raw.push_back(apvts.getRawParameterValue(paramId(i)));
    }
    engine = pk_new(44100.0f);
    uiScale.store(lastScale());
    startTimerHz(15);
}

PkProcessor::~PkProcessor()
{
    stopTimer();
    loader.removeAllJobs(true, 10000);
    link.stop();
    pk_free(engine);
}

/* the size last used, in Documents/STR34M1X/settings.xml: a new instance opens at it */
juce::File PkProcessor::userFolder() { return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("STR34M1X"); }
static juce::File settingsFile() { return PkProcessor::userFolder().getChildFile("settings.xml"); }
float PkProcessor::lastScale()
{
    if (auto xml = juce::XmlDocument::parse(settingsFile()))
        if (xml->hasAttribute("uiScale"))
            return (float)juce::jlimit(0.35, 1.5, xml->getDoubleAttribute("uiScale"));
    return -1.0f;
}
void PkProcessor::rememberScale(float s)
{
    if (s <= 0.0f) return;
    juce::XmlElement xml("PKSETTINGS");
    if (auto old = juce::XmlDocument::parse(settingsFile())) xml = *old;
    xml.setAttribute("uiScale", (double)juce::jlimit(0.35f, 1.5f, s));
    settingsFile().getParentDirectory().createDirectory();
    xml.writeTo(settingsFile());
}

bool PkProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
    auto out = layouts.getMainOutputChannelSet(), in = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return in == out;
}

void PkProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    rate = sampleRate > 0 ? sampleRate : 44100.0;
    pk_set_rate(engine, (float)rate);
    if (refReady.load() && std::abs(refRate.load() - rate) > 0.5) refReady.store(false);   /* (the timer loads it again at this rate) */
    for (int i = 0; i < PK_NPARAM; i++) pk_param(engine, i, raw[(size_t)i]->load());
    size_t n = (size_t)juce::jmax(1, samplesPerBlock);
    for (auto *v : { &phL, &phR, &outL, &outR, &refBlkL, &refBlkR, &monoBuf }) v->assign(n, 0.0f);
}

void PkProcessor::reset() { pk_reset(engine); }

void PkProcessor::setValue(int i, float v)
{
    auto *p = params[(size_t)i];
    swtd::gestureBegin(p);
    p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(0.0f, pk_param_max(i), v)));
    swtd::gestureEnd(p);
}

void PkProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    const int n = buffer.getNumSamples();
    const int chans = juce::jmin(buffer.getNumChannels(), getTotalNumOutputChannels());
    if (n <= 0 || chans <= 0) return;
    if ((int)phL.size() < n) for (auto *v : { &phL, &phR, &outL, &outR, &refBlkL, &refBlkR, &monoBuf }) v->resize((size_t)n);
    for (int i = 0; i < PK_NPARAM; i++) pk_param(engine, i, raw[(size_t)i]->load());

    /* the song's position and whether it plays (no transport, as in the standalone app: always playing) */
    bool isPlaying = true;
    if (auto *ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            isPlaying = pos->getIsPlaying();
            if (auto t = pos->getTimeInSeconds()) songSeconds.store(*t);
        }
    if (isPlaying && !wasPlaying) pk_reset_integrated(engine);       /* (each play starts a new measurement) */
    if (resetIntegrated.exchange(false)) pk_reset_integrated(engine);
    wasPlaying = isPlaying;
    playing.store(isPlaying);

    /* the reference's samples for this block (it moves on while the song plays) */
    const float *rl = nullptr, *rr = nullptr;
    if (refReady.load()) {
        juce::SpinLock::ScopedTryLockType tl(refLock);
        if (tl.isLocked() && ref && ref->getNumSamples() > 0) {
            if (refRestart.exchange(false)) refPos = 0;
            const int len = ref->getNumSamples();
            const float *s0 = ref->getReadPointer(0), *s1 = ref->getReadPointer(juce::jmin(1, ref->getNumChannels() - 1));
            juce::int64 p = refPos % len;
            for (int i = 0; i < n; i++) {
                refBlkL[(size_t)i] = s0[p]; refBlkR[(size_t)i] = s1[p];
                if (isPlaying && ++p >= len) p = 0;
            }
            refPos = p;
            rl = refBlkL.data(); rr = refBlkR.data();
        }
    }

    const float *il = buffer.getReadPointer(0);
    const float *ir = chans > 1 ? buffer.getReadPointer(1) : nullptr;
    pk_process(engine, il, ir, rl, rr, outL.data(), outR.data(), phL.data(), phR.data(), n);
    if (chans > 1) {
        buffer.copyFrom(0, 0, outL.data(), n);
        buffer.copyFrom(1, 0, outR.data(), n);
    } else {
        auto *o = buffer.getWritePointer(0);
        for (int i = 0; i < n; i++) o[i] = 0.5f * (outL[(size_t)i] + outR[(size_t)i]);
    }
    link.push(phL.data(), phR.data(), n, rate);

    momentary.store(pk_momentary(engine)); shortTerm.store(pk_short_term(engine)); integrated.store(pk_integrated(engine));
    peakDb.store(pk_peak_db(engine)); bassLost.store(pk_bass_lost(engine)); monoLoss.store(pk_mono_loss(engine));
    platformGain.store(pk_platform_gain_db(engine)); refGainDb.store(pk_ref_gain_db(engine));
}

/* ------------------------------------------------------------------------------------ link --- */
void PkProcessor::startLink()
{
    linkWanted = true;
    if (!link.running()) link.start();
}

void PkProcessor::poll()
{
    if (linkWanted && !link.running()) link.start();
    /* the reference, as the project had it (or again at a new sample rate) */
    if (refFailed.exchange(false)) refPath = {};
    if (refPath.isNotEmpty() && !refReady.load() && loader.getNumJobs() == 0) {
        juce::File f(refPath);
        if (f.existsAsFile()) loadReference(f); else refPath = {};
    }
    for (auto &c : link.takeCommands()) handle(c);
    if (link.running()) sendStatus();
}

void PkProcessor::handle(const juce::String &json)
{
    auto v = juce::JSON::parse(json);
    if (!v.isObject()) return;
    if (v.hasProperty("set")) {
        auto what = v["set"].toString();
        float x = (float)(double)v["v"];
        if (what == "source") setValue(P_SOURCE, x);
        else if (what == "platform") setValue(P_PLATFORM, x);
        else if (what == "mono") setValue(P_MONO, x);
    }
    if (v.hasProperty("note")) {
        auto t = v["note"].toString().trim().substring(0, 60);
        if (t.isEmpty()) return;
        double s = songSeconds.load();
        notes.push_back({ s, t });
        if (notes.size() > 99) notes.erase(notes.begin());
        notesChanged = true;
        link.broadcast("{\"toast\":" + juce::JSON::toString(juce::var("NOTE AT " + pkSongTime(s) + ": " + t)) + "}");
    }
}

void PkProcessor::sendStatus()
{
    auto *o = new juce::DynamicObject();
    auto r1 = [](float x) { return std::round(x * 10.0f) / 10.0f; };
    o->setProperty("st", r1(shortTerm.load())); o->setProperty("int", r1(integrated.load()));
    o->setProperty("mom", r1(momentary.load())); o->setProperty("peak", r1(juce::jmax(-70.0f, peakDb.load())));
    o->setProperty("bass", std::round(bassLost.load() * 100.0f) / 100.0f); o->setProperty("mloss", std::round(monoLoss.load() * 100.0f) / 100.0f);
    o->setProperty("pgain", r1(platformGain.load()));
    o->setProperty("plat", (int)std::lround(value(P_PLATFORM))); o->setProperty("src", (int)std::lround(value(P_SOURCE)));
    o->setProperty("mono", (int)std::lround(value(P_MONO))); o->setProperty("match", (int)std::lround(value(P_MATCH)));
    o->setProperty("bypass", value(P_BYPASS) > 0.5f ? 1 : 0);
    o->setProperty("ref", hasReference() ? referenceName() : juce::String());
    o->setProperty("listeners", link.listeners());
    link.setStatus(juce::JSON::toString(juce::var(o), true));
}

/* ------------------------------------------------------------------------------- reference --- */
juce::String PkProcessor::referenceName() const { juce::SpinLock::ScopedLockType l(refLock); return refName; }

void PkProcessor::clearReference()
{
    std::unique_ptr<juce::AudioBuffer<float>> old;
    {
        juce::SpinLock::ScopedLockType l(refLock);
        refReady.store(false);
        old = std::move(ref);
        refPos = 0;
        refName = {};
    }
    refPath = {};
    pk_set_ref_loudness(engine, -70.0f);
    if (value(P_SOURCE) > 0.5f) setValue(P_SOURCE, 0.0f);
}

void PkProcessor::loadReference(const juce::File &f, std::function<void(bool)> done)
{
    refPath = f.getFullPathName();
    refReady.store(false);
    const double target = rate;
    loader.addJob([this, f, target, done] {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd(fm.createReaderFor(f));
        bool ok = false;
        if (rd && rd->lengthInSamples > 0 && rd->sampleRate > 0) {
            const juce::int64 maxLen = (juce::int64)(rd->sampleRate * 60.0 * 12.0);          /* (12 minutes at most) */
            const int len = (int)juce::jmin(rd->lengthInSamples, maxLen);
            juce::AudioBuffer<float> src(2, len);
            rd->read(&src, 0, len, 0, true, rd->numChannels > 1);
            if (rd->numChannels == 1) src.copyFrom(1, 0, src, 0, 0, len);
            auto out = std::make_unique<juce::AudioBuffer<float>>();
            if (std::abs(rd->sampleRate - target) < 0.5) *out = std::move(src);
            else {
                const double ratio = rd->sampleRate / target;
                const int outLen = (int)((double)len / ratio);
                out->setSize(2, outLen);
                for (int c = 0; c < 2; c++) {
                    juce::LagrangeInterpolator li;
                    li.process(ratio, src.getReadPointer(c), out->getWritePointer(c), outLen);
                }
            }
            float lu = pk_measure(out->getReadPointer(0), out->getReadPointer(1), out->getNumSamples(), (float)target);
            {
                juce::SpinLock::ScopedLockType l(refLock);
                std::swap(ref, out);
                refPos = 0;
                refName = f.getFileNameWithoutExtension();
            }
            pk_set_ref_loudness(engine, lu);
            refRate.store(target);
            refReady.store(true);
            ok = true;
        }
        if (!ok) refFailed.store(true);
        if (done) juce::MessageManager::callAsync([done, ok] { done(ok); });
        /* (the old buffer goes with 'out' here, outside the lock) */
    });
}

/* ----------------------------------------------------------------------------------- state --- */
void PkProcessor::getStateInformation(juce::MemoryBlock &dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    xml->setAttribute("uiScale", (double)uiScale.load());
    xml->setAttribute("link", linkWanted ? 1 : 0);
    {   /* the chosen address itself (an index points elsewhere once a network card comes or goes) */
        auto a = link.addresses();
        int i = addressIndex.load();
        if (i > 0 && i < a.size()) xml->setAttribute("addressIp", a[i]);
    }
    xml->setAttribute("reference", refPath);
    auto *ns = xml->createNewChildElement("NOTES");
    for (auto &n : notes) { auto *e = ns->createNewChildElement("NOTE"); e->setAttribute("t", n.seconds); e->setAttribute("text", n.text); }
    copyXmlToBinary(*xml, dest);
}

void PkProcessor::setStateInformation(const void *data, int size)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, size));
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    double v = xml->getDoubleAttribute("uiScale", (double)lastScale());
    uiScale.store(v > 0.0 ? (float)juce::jlimit(0.35, 1.5, v) : -1.0f);
    if (xml->getIntAttribute("link", 0)) linkWanted = true;            /* (the timer starts it) */
    {   /* the address chosen with NET, if this computer still has it; else the real network card (first) */
        auto ip = xml->getStringAttribute("addressIp");
        addressIndex.store(ip.isEmpty() ? 0 : juce::jmax(0, link.addresses().indexOf(ip)));
    }
    auto rp = xml->getStringAttribute("reference");
    if (rp.isNotEmpty() && rp != refPath) { refPath = rp; refReady.store(false); }
    notes.clear();
    if (auto *ns = xml->getChildByName("NOTES"))
        for (auto *e : ns->getChildIterator()) notes.push_back({ e->getDoubleAttribute("t"), e->getStringAttribute("text") });
    notesChanged = true;
    if (auto *ns = xml->getChildByName("NOTES")) xml->removeChildElement(ns, true);
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor *PkProcessor::createEditor() { return new PkEditor(*this); }

juce::AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new PkProcessor(); }
