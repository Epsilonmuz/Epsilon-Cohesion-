// Plugin-level integration tests (handoff §06 gates that apply to M1).
//
//   * Monitor is bit-identical for float and double, every rate 44.1-192 kHz and
//     host block sizes 1..4096, including NaN, Inf, -0.0, denormals and >0 dBFS.
//   * Zero latency, zero tail.
//   * No heap allocation inside processBlock (global operator new is hooked).
//   * End-to-end measurement through the plugin matches the core vectors.
//   * UI state survives save/restore.
//   * Editor snapshots (PNG) and paint timing are written to the evidence dir.
#include "support/Check.h"
#include "support/Signals.h"

#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <atomic>
#include <functional>
#include <chrono>
#include <cstring>
#include <limits>
#include <new>

// ---- Allocation guard ---------------------------------------------------------------
namespace allocguard
{
thread_local bool armed = false;
std::atomic<long> violations { 0 };
struct Scope { Scope() { armed = true; } ~Scope() { armed = false; } };
} // namespace allocguard

void* operator new (std::size_t n)
{
    if (allocguard::armed) allocguard::violations.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t n) { return operator new (n); }
void* operator new (std::size_t n, const std::nothrow_t&) noexcept
{
    if (allocguard::armed) allocguard::violations.fetch_add (1, std::memory_order_relaxed);
    return std::malloc (n ? n : 1);
}
void* operator new[] (std::size_t n, const std::nothrow_t& t) noexcept { return operator new (n, t); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

namespace
{
juce::File evidenceDir;

template <typename Sample>
void fillHostile (juce::AudioBuffer<Sample>& b, std::uint64_t seed)
{
    auto noise = sig::noise (seed, 1.4, (size_t) b.getNumSamples() * 2);
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (c, i, (Sample) noise[(size_t) (c * b.getNumSamples() + i)]);
    const int n = b.getNumSamples();
    auto* l = b.getWritePointer (0);
    if (n > 0) l[0] = std::numeric_limits<Sample>::quiet_NaN();
    if (n > 1) l[1] = std::numeric_limits<Sample>::infinity();
    if (n > 2) l[2] = -std::numeric_limits<Sample>::infinity();
    if (n > 3) l[3] = (Sample) -0.0;
    if (n > 4) l[4] = std::numeric_limits<Sample>::denorm_min();
    if (n > 5) l[5] = (Sample) 3.5;
}

template <typename Sample>
bool bitIdenticalRun (CohesionProcessor& p, double rate, int block, int blocks)
{
    p.setRateAndBufferSizeDetails (rate, block);
    p.prepareToPlay (rate, block);
    juce::MidiBuffer midi;
    juce::AudioBuffer<Sample> buffer (2, block), original (2, block);
    bool identical = true;
    for (int k = 0; k < blocks; ++k)
    {
        fillHostile (buffer, (std::uint64_t) (k + 1));
        original.makeCopyOf (buffer, true);
        {
            allocguard::Scope guard;
            p.processBlock (buffer, midi);
        }
        for (int c = 0; c < 2; ++c)
            identical = identical && std::memcmp (buffer.getReadPointer (c), original.getReadPointer (c), sizeof (Sample) * (size_t) block) == 0;
    }
    p.releaseResources();
    return identical;
}

void feed (CohesionProcessor& p, const std::vector<float>& l, const std::vector<float>& r, int block)
{
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> buffer (2, block);
    for (size_t pos = 0; pos < l.size(); pos += (size_t) block)
    {
        const int n = (int) std::min<size_t> ((size_t) block, l.size() - pos);
        buffer.setSize (2, n, false, false, true);
        buffer.copyFrom (0, 0, l.data() + pos, n);
        buffer.copyFrom (1, 0, r.data() + pos, n);
        p.processBlock (buffer, midi);
    }
}

// Mirrors what a host wrapper does: create via createEditorAndMakeActive() and call
// editorBeingDeleted() before destroying the editor.
struct EditorDeleter
{
    void operator() (CohesionEditor* e) const
    {
        if (e == nullptr) return;
        e->getAudioProcessor()->editorBeingDeleted (e);
        delete e;
    }
};
using EditorPtr = std::unique_ptr<CohesionEditor, EditorDeleter>;

EditorPtr openEditor (CohesionProcessor& p)
{
    EditorPtr e (dynamic_cast<CohesionEditor*> (p.createEditorAndMakeActive()));
    if (e == nullptr)
    {
        std::printf ("    FATAL: editor could not be created\n");
        std::fflush (stdout);
        std::abort();
    }
    return e;
}
} // namespace

TEST_CASE ("Reports zero latency and tail; supports double precision; layouts")
{
    CohesionProcessor p;
    p.prepareToPlay (48000.0, 512);
    EXPECT (p.getLatencySamples() == 0);
    EXPECT (p.getTailLengthSeconds() == 0.0);
    EXPECT (p.supportsDoublePrecisionProcessing());

    using L = juce::AudioProcessor::BusesLayout;
    L stereo, mono, mixed;
    stereo.inputBuses.add (juce::AudioChannelSet::stereo()); stereo.outputBuses.add (juce::AudioChannelSet::stereo());
    mono.inputBuses.add (juce::AudioChannelSet::mono());     mono.outputBuses.add (juce::AudioChannelSet::mono());
    mixed.inputBuses.add (juce::AudioChannelSet::mono());    mixed.outputBuses.add (juce::AudioChannelSet::stereo());
    EXPECT (p.checkBusesLayoutSupported (stereo));
    EXPECT (p.checkBusesLayoutSupported (mono));
    EXPECT (! p.checkBusesLayoutSupported (mixed));
}

TEST_CASE ("Monitor is bit-identical (float + double, 44.1-192 kHz, blocks 1-4096), no callback allocation")
{
    for (bool withEditor : { false, true })
    {
        CohesionProcessor p;
        auto editor = withEditor ? openEditor (p) : EditorPtr {};
        allocguard::violations = 0;
        bool allFloat = true, allDouble = true;
        for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
            for (int block : { 1, 17, 64, 511, 1024, 4096 })
            {
                const int blocks = juce::jmax (4, 8192 / block);
                allFloat = allFloat && bitIdenticalRun<float> (p, rate, block, blocks);
                allDouble = allDouble && bitIdenticalRun<double> (p, rate, block, blocks);
                if (editor) editor->pumpAnalysisForTest (0.0);
            }
        std::printf ("    info editor=%s float=%s double=%s allocations-in-callback=%ld\n", withEditor ? "open" : "closed",
                     allFloat ? "identical" : "DIFFERENT", allDouble ? "identical" : "DIFFERENT", allocguard::violations.load());
        EXPECT (allFloat);
        EXPECT (allDouble);
        EXPECT (allocguard::violations.load() == 0);
    }
}

TEST_CASE ("Allocation guard detects an allocation (control)")
{
    allocguard::violations = 0;
    {
        allocguard::Scope guard;
        // An explicit ::operator new call cannot be elided (unlike a new-expression).
        void* volatile probe = ::operator new (16);
        ::operator delete (probe);
    }
    EXPECT (allocguard::violations.load() == 1);
}

TEST_CASE ("End-to-end measurement through the plugin")
{
    CohesionProcessor p;
    const double rate = 48000.0;
    p.setRateAndBufferSizeDetails (rate, 480);
    p.prepareToPlay (rate, 480);
    auto editor = openEditor (p);
    juce::AudioBuffer<float> warm (2, 1); warm.clear(); juce::MidiBuffer midi; p.processBlock (warm, midi); // apply reset
    editor->pumpAnalysisForTest (0.0);

    // RMS window = 1 s (index 2). Choose ~1 kHz with integer periods in the quantized window.
    p.uiState().setProperty ("rmsWindowIndex", 2, nullptr);
    editor.reset();
    editor = openEditor (p);
    p.processBlock (warm, midi);
    editor->pumpAnalysisForTest (0.0);

    const double t = std::lround (rate / cohesion::kFrameLength) * (double) cohesion::kFrameLength / rate;
    const double freq = std::round (1000.0 * t) / t;
    auto s = sig::sine (freq, 0.1, rate, (size_t) rate * 2);
    feed (p, s, s, 480);
    editor->pumpAnalysisForTest (1.0);
    auto snap = editor->snapshotForTest();
    EXPECT_NEAR (snap.rms.dbfs[0], -23.0103, 0.0005, "RMS L, -20 dBFS peak sine via plugin");
    EXPECT_NEAR (snap.correlation.correlation, 1.0, 1e-9, "correlation identical via plugin");
    EXPECT_NEAR (snap.peak[0].maxHold, 0.1, 1e-6, "sample peak via plugin");
    EXPECT (snap.droppedFrames == 0);

    feed (p, s, sig::scaled (s, -1.0f), 480);
    editor->pumpAnalysisForTest (2.0);
    EXPECT_NEAR (editor->snapshotForTest().correlation.correlation, -1.0, 1e-9, "correlation inverted via plugin");

    std::vector<float> z (96000, 0.0f);
    feed (p, z, z, 480);
    editor->pumpAnalysisForTest (3.0);
    EXPECT (editor->snapshotForTest().correlation.status == cohesion::CorrelationStatus::silent);
}

TEST_CASE ("Audio callback cost (evidence): share of the real-time budget")
{
    // Monitor + analysis tap, stereo, editor attached and drained like the 60 Hz UI.
    for (double rate : { 48000.0, 192000.0 })
    {
        CohesionProcessor p;
        constexpr int block = 256;
        p.setRateAndBufferSizeDetails (rate, block);
        p.prepareToPlay (rate, block);
        auto editor = openEditor (p);
        juce::MidiBuffer midi;
        juce::AudioBuffer<float> buffer (2, block);
        auto noise = sig::noise (77, 0.5, (size_t) block * 2);
        for (int c = 0; c < 2; ++c) buffer.copyFrom (c, 0, noise.data() + c * block, block);

        const int blocks = (int) (rate * 20.0 / block); // 20 s of audio
        const int blocksPerUiTick = (int) (rate / 60.0 / block) + 1;
        double audioSeconds = 0.0;
        for (int k = 0; k < blocks; ++k)
        {
            const auto t0 = std::chrono::steady_clock::now();
            p.processBlock (buffer, midi);
            audioSeconds += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            if (k % blocksPerUiTick == 0) editor->pumpAnalysisForTest ((double) k);
        }
        const double share = 100.0 * audioSeconds / 20.0;
        std::printf ("    info audio-thread cost @%.0f kHz stereo, block %d: %.3f %% of real time (%.1f ns/sample-frame)\n",
                     rate / 1000.0, block, share, 1.0e9 * audioSeconds / (20.0 * rate));
        EXPECT (share < 5.0); // regression guard; generous for shared CI runners
        EXPECT (editor->snapshotForTest().droppedFrames == 0);
    }
}

TEST_CASE ("UI state round-trips through the host session")
{
    juce::MemoryBlock blob;
    {
        CohesionProcessor p;
        p.uiState().setProperty ("rmsWindowIndex", 3, nullptr);
        p.uiState().setProperty ("waveSpanIndex", 0, nullptr);
        p.getStateInformation (blob);
    }
    CohesionProcessor q;
    q.setStateInformation (blob.getData(), (int) blob.getSize());
    EXPECT ((int) q.uiState().getProperty ("rmsWindowIndex") == 3);
    EXPECT ((int) q.uiState().getProperty ("waveSpanIndex") == 0);
    q.setStateInformation ("garbage", 7); // must not crash or reset
    EXPECT ((int) q.uiState().getProperty ("rmsWindowIndex") == 3);
}

TEST_CASE ("Editor snapshots and paint cost (evidence)")
{
    CohesionProcessor p;
    const double rate = 48000.0;
    p.setRateAndBufferSizeDetails (rate, 512);
    p.prepareToPlay (rate, 512);
    auto editor = openEditor (p);
    juce::AudioBuffer<float> warm (2, 1); warm.clear(); juce::MidiBuffer midi; p.processBlock (warm, midi);
    editor->pumpAnalysisForTest (0.0);

    // Deterministic TEST SIGNAL (not music): 55 Hz bass partly anti-phase, a decaying
    // 220 Hz tone, white noise bursts, one 0.5 dB over. Documented in docs/TEST_MATRIX.md.
    const size_t n = (size_t) (rate * 4.0);
    std::vector<float> l (n), r (n);
    auto hiss = sig::noise (5, 0.08, n);
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / rate;
        const double bass = 0.35 * std::sin (2 * sig::kPi * 55.0 * t);
        const double tone = 0.3 * std::exp (-3.0 * std::fmod (t, 0.5)) * std::sin (2 * sig::kPi * 220.0 * t);
        const double burst = std::fmod (t, 1.0) < 0.12 ? hiss[i] * 4.0 : hiss[i] * 0.3;
        l[i] = (float) (bass + tone + burst);
        r[i] = (float) (-0.6 * bass + tone + burst * 0.7);
    }
    l[n / 2] = 1.06f;
    feed (p, l, r, 512);
    editor->pumpAnalysisForTest (10.0);
    const auto& snap = editor->snapshotForTest();
    const double column = 64.0 * std::ceil (4.0 * rate / 64.0 / (double) AnalysisModel::kWaveColumns) / rate;
    EXPECT_NEAR (snap.waveSpanSeconds, 4.0, column, "waveform span matches 4 s selection (within 1 column)");
    EXPECT (snap.peak[0].overs == 1);

    evidenceDir.createDirectory();
    for (float scale : { 1.0f, 2.0f })
    {
        juce::Image img (juce::Image::ARGB, (int) (CohesionEditor::kBaseWidth * scale), (int) (CohesionEditor::kBaseHeight * scale), true);
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (scale));
        editor->paintEntireComponent (g, true); // warm glyph/path caches before timing
        const auto start = std::chrono::steady_clock::now();
        constexpr int frames = 30;
        for (int f = 0; f < frames; ++f)
            editor->paintEntireComponent (g, true);
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - start).count() / frames;
        std::printf ("    info full-editor software paint @%.0fx: %.2f ms/frame (budget 33.3 ms @30 FPS, 16.7 ms @60 FPS)\n", scale, ms);
        auto file = evidenceDir.getChildFile ("editor_testsignal_" + juce::String ((int) scale) + "x.png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        EXPECT (out.openedOk() && juce::PNGImageFormat().writeImageToStream (img, out));
    }
    {   // Guide mode render
        editor->setGuideForTest (true);
        juce::Image img (juce::Image::ARGB, CohesionEditor::kBaseWidth * 2, CohesionEditor::kBaseHeight * 2, true);
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        editor->paintEntireComponent (g, true);
        auto file = evidenceDir.getChildFile ("editor_guide_2x.png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        EXPECT (out.openedOk() && juce::PNGImageFormat().writeImageToStream (img, out));
        editor->setGuideForTest (false);
    }
}

TEST_CASE ("Manual screenshots: real editor in documented states (evidence)")
{
    // Each state is produced by feeding the plugin a labelled deterministic signal.
    struct State { const char* name; std::function<void (std::vector<float>&, std::vector<float>&)> make; };
    const double rate = 48000.0;
    const size_t n = (size_t) rate * 3;
    auto tone = sig::sine (220.0, 0.25, rate, n);
    auto hiss = sig::noise (9, 0.05, n);
    std::vector<State> states {
        { "silence",  [&] (auto& l, auto& r) { l.assign (n, 0.0f); r.assign (n, 0.0f); } },
        { "mono",     [&] (auto& l, auto& r) { l = tone; r = tone; } },
        { "inverted", [&] (auto& l, auto& r) { l = tone; r = sig::scaled (tone, -1.0f); } },
        { "wide",     [&] (auto& l, auto& r) { l.resize (n); r.resize (n); for (size_t i = 0; i < n; ++i) { l[i] = tone[i] + hiss[i]; r[i] = tone[i] * 0.4f - hiss[i]; } } },
    };
    for (auto& st : states)
    {
        CohesionProcessor p;
        p.setRateAndBufferSizeDetails (rate, 512);
        p.prepareToPlay (rate, 512);
        auto editor = openEditor (p);
        juce::AudioBuffer<float> warm (2, 1); warm.clear(); juce::MidiBuffer midi; p.processBlock (warm, midi);
        editor->pumpAnalysisForTest (0.0);
        std::vector<float> l, r;
        st.make (l, r);
        feed (p, l, r, 512);
        editor->pumpAnalysisForTest (10.0);
        juce::Image img (juce::Image::ARGB, CohesionEditor::kBaseWidth * 2, CohesionEditor::kBaseHeight * 2, true);
        juce::Graphics g (img);
        g.addTransform (juce::AffineTransform::scale (2.0f));
        editor->paintEntireComponent (g, true);
        auto file = evidenceDir.getChildFile (juce::String ("manual_") + st.name + "_2x.png");
        file.deleteFile();
        juce::FileOutputStream out (file);
        EXPECT (out.openedOk() && juce::PNGImageFormat().writeImageToStream (img, out));
    }
}

int main (int argc, char** argv)
{
    // Unbuffered: keeps log lines if a test crashes. (_IOLBF with size 0 is an
    // invalid parameter on MSVC and fast-fails with 0xc0000409.)
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    juce::ScopedJuceInitialiser_GUI gui;
    evidenceDir = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File::getCurrentWorkingDirectory().getChildFile ("evidence");
    return check::runAll ("plugin");
}
