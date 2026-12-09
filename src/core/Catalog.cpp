#include "Catalog.h"

namespace gx
{
static const juce::String kHfAce = "https://huggingface.co/audio-cpp/audio.cpp-gguf/resolve/main/ACE-Step1.5-GGUF/turbo/";
static const juce::String kHfStem = "https://huggingface.co/audio-cpp/audio.cpp-gguf/resolve/main/HTDemucs-6stems-GGUF/";
static const juce::String kHfSa = "https://huggingface.co/audio-cpp/audio.cpp-gguf/resolve/main/";
static const juce::String kHfYue = "https://huggingface.co/audio-cpp/Yue2-3B-GGUF/resolve/main/";
static const juce::String kHfMag = "https://huggingface.co/audio-cpp/Magenta-RealTime-2-GGUF/resolve/main/";

const std::vector<ModelSpec>& catalog()
{
    static const std::vector<ModelSpec> c = {
        { "magenta-small", "magenta_realtime_2", "light",
          "Magenta RealTime 2 Small (ligero)", "Magenta RealTime 2 Small (light)",
          "Instrumental rapido y ligero (230M). Ideal para ordenadores modestos, loops y frases. Sin voz.",
          "Fast, lightweight instrumental generator (230M). Ideal for modest computers, loops and phrases. No vocals.",
          "CC-BY-4.0 (Google Magenta)",
          { { kHfMag + "magenta-rt2-small-q8_0.gguf", "magenta-rt2-small-q8_0.gguf", "0b09d7a32bbb0e389fc204dd7be996a5c908699db34fbf0b3eb42f27ae2d3d99", 1326277984 } },
          "magenta-rt2-small-q8_0.gguf", 1.3, 4.0, 2.0, 2.8, 0.6, false, 120 },

        { "magenta-base", "magenta_realtime_2", "light",
          "Magenta RealTime 2 Base (equilibrado)", "Magenta RealTime 2 Base (balanced)",
          "Version grande de Magenta (2.4B): mas detalle y coherencia que Small. Instrumental, sin voz.",
          "Larger Magenta (2.4B): more detail and coherence than Small. Instrumental, no vocals.",
          "CC-BY-4.0 (Google Magenta)",
          { { kHfMag + "magenta-rt2-base-q8_0.gguf", "magenta-rt2-base-q8_0.gguf", "4b4068b02a2cabd31a3731f3f0730fbdf983f4fc8113f0e23a43ee7efca80db3", 3665006528 } },
          "magenta-rt2-base-q8_0.gguf", 3.7, 8.0, 4.0, 8.0, 3.0, false, 120 },

        { "sa3-small", "stable_audio", "light",
          "Stable Audio 3 Small (loops y texturas)", "Stable Audio 3 Small (loops and textures)",
          "Muy ligero y rapido (Stability AI). Instrumental: bueno para loops, texturas, ambientes y samples cortos. Sin voz.",
          "Very light and fast (Stability AI). Instrumental: great for loops, textures, ambience and short samples. No vocals.",
          "Stability AI Community License (free below 1 M$ revenue; Powered by Stability AI)",
          { { kHfSa + "Stable-Audio-3-Small-Music-GGUF/stable-audio-3-small-music-q8_0.gguf", "stable-audio-3-small-music-q8_0.gguf", "a6d9176e11b857409b28cf5a69f4fefd8f3e61907b3b10d867f1f4c0a7eb9418", 1683576608 } },
          "stable-audio-3-small-music-q8_0.gguf", 1.6, 4.0, 2.0, 3.0, 0.5, false, 120 },

        { "sa3-medium", "stable_audio", "light",
          "Stable Audio 3 Medium (calidad instrumental)", "Stable Audio 3 Medium (instrumental quality)",
          "Version grande de Stable Audio 3: mas detalle y coherencia que Small. Instrumental, sin voz.",
          "Larger Stable Audio 3: more detail and coherence than Small. Instrumental, no vocals.",
          "Stability AI Community License (free below 1 M$ revenue; Powered by Stability AI)",
          { { kHfSa + "Stable-Audio-3-Medium-GGUF/stable-audio-3-medium-q8_0.gguf", "stable-audio-3-medium-q8_0.gguf", "d239eba564bd049b6fc0b103ee51cf179dc1a836ac7904c0d50088c6d45018a3", 3582601408 } },
          "stable-audio-3-medium-q8_0.gguf", 3.4, 8.0, 4.0, 8.0, 2.0, false, 120 },

        { "sa3-sfx", "stable_audio", "tool",
          "Stable Audio 3 SFX (efectos de sonido)", "Stable Audio 3 SFX (sound effects)",
          "Para el modo SFX: efectos, ruidos, animales, ambientes y golpes a partir de texto. No sirve para musica.",
          "For SFX mode: sound effects, noises, animals, ambiences and hits from text. Not for music.",
          "Stability AI Community License (free below 1 M$ revenue; Powered by Stability AI)",
          { { kHfSa + "Stable-Audio-3-Small-SFX-GGUF/stable-audio-3-small-sfx-q8_0.gguf", "stable-audio-3-small-sfx-q8_0.gguf", "bfe435d2c5841868a7025433929ee250e51e491be369a279f341221539c71841", 1683576512 } },
          "stable-audio-3-small-sfx-q8_0.gguf", 1.6, 4.0, 2.0, 3.0, 0.5, false, 120 },   // speeds as Small Music (same architecture; SFX not yet measured)

        { "ace-turbo", "ace_step", "quality",
          "ACE-Step 1.5 Turbo (calidad)", "ACE-Step 1.5 Turbo (quality)",
          "Calidad alta, 48 kHz estereo, canciones completas. Admite voz y letra (opcional). Pesado: mejor con 8 GB de VRAM o paciencia en CPU.",
          "High quality 48 kHz stereo, full songs. Supports vocals and lyrics (optional). Heavy: best with 8 GB VRAM, or patience on CPU.",
          "MIT (ACE-Step)",
          { { kHfAce + "ace-step-1.5-turbo-q8_0.gguf", "ace-step-1.5-turbo-q8_0.gguf", "1f0015f81c10a1182531e6207c7aeaa060b8cad3470a2f88daa3cb74ed636e63", 6185468096 } },
          "", 6.2, 12.0, 8.0, 6.5, 1.5, true, 300 },

        { "ace-turbo-bf16", "ace_step", "quality",
          "ACE-Step 1.5 Turbo (maxima calidad)", "ACE-Step 1.5 Turbo (maximum quality)",
          "Misma familia sin cuantizar (bf16): la fidelidad mas alta. Necesita mucha RAM/VRAM.",
          "Same model unquantised (bf16): the highest fidelity. Needs a lot of RAM/VRAM.",
          "MIT (ACE-Step)",
          { { kHfAce + "ace-step-1.5-turbo-bf16.gguf", "ace-step-1.5-turbo-bf16.gguf", "7aa8cc911bb7e47647bba619cf25afc22a42e35c568a102cd9a3b28a54b94013", 10090406336 } },
          "", 10.1, 16.0, 12.0, 8.0, 2.0, true, 300 },

        { "yue2-q4", "yue2", "quality",
          "YuE2 3B (canciones con voz)", "YuE2 3B (songs with vocals)",
          "Canciones completas con voz y letra (el modelo que usa Minimal Composer). Necesita letra y un estilo; no sirve para instrumentales puros.",
          "Full songs with vocals and lyrics (the model Minimal Composer uses). Needs lyrics and a style; not for pure instrumentals.",
          "CC-BY-NC-4.0",
          { { kHfYue + "yue2-3b-q4_0.gguf", "yue2-3b-q4_0.gguf", "b80215b59a7fe41a4c76b6163c0ae1031672f892b5951d66fefaa2053a815029", 2665641504 },
            { kHfYue + "yue2-vae-f16.gguf", "yue2-vae-f16.gguf", "d4f4a05d8f291ae820cd1e43609da3fa91b56465810091a2b08c3350b751719d", 265218656 },
            { kHfYue + "sidecars/yue2-generation-config.json", "sidecars/yue2-generation-config.json", "", 466 },
            { kHfYue + "sidecars/yue2-model-config.json", "sidecars/yue2-model-config.json", "", 959 },
            { kHfYue + "sidecars/yue2-qwen.tiktoken", "sidecars/yue2-qwen.tiktoken", "b2b1b8dfb5cc5f024bafc373121c6aba3f66f9a5a0269e243470a1de16a33186", 2561218 },
            { kHfYue + "sidecars/yue2-vae-config.json", "sidecars/yue2-vae-config.json", "", 1378 } },
          "", 2.8, 8.0, 4.0, 10.8, 1.2, true, 180 },   // CPU measured (10 s in 108 s); on a GTX 1650 (Turing) the GPU output is garbage -> auto fallback to CPU

        { "stems6", "htdemucs_6stems", "tool",
          "Separador de stems (opcional)", "Stem separator (optional)",
          "Separa un clip en 6 pistas arrastrables: bateria, bajo, voz, otros, guitarra y piano. Diminuto y rapido (HTDemucs).",
          "Splits a clip into 6 draggable tracks: drums, bass, vocals, other, guitar and piano. Tiny and fast (HTDemucs).",
          "MIT (Meta Demucs)",
          { { kHfStem + "htdemucs-6stems-q8_0.gguf", "htdemucs-6stems-q8_0.gguf", "71f3d65681a25c28fbf6278fee579f810312eae47d3b26eb04bcd77c77934c0d", 42477600 } },
          "htdemucs-6stems-q8_0.gguf", 0.04, 2.0, 1.0, 5.0, 1.9, false, 600 },
    };
    return c;
}

const ModelSpec* findModel (const juce::String& id)
{
    for (auto& m : catalog()) if (m.id == id) return &m;
    return nullptr;
}

WorkerSpec workerSpec()
{
    const juce::String base = "https://github.com/0xShug0/audio.cpp/releases/download/v0.9.6/audio-v0.9.6-bin-";
#if JUCE_WINDOWS
    return { base + "windows-x64-vulkan.zip", "94c6e1df6d98176eb5f0e3ad6c16e419f548bce3c65ccd8da97abf4c3966a7aa", "zip", "audio.cpp v0.9.6 (Windows, Vulkan+CPU)", 87148788 };
#elif JUCE_MAC && JUCE_ARM
    return { base + "macos-arm64-metal.tar.gz", "11848bf10d1142f18ec852051ff8dcd90c12b65b95e6f902b487bae565e3dfe0", "tgz", "audio.cpp v0.9.6 (macOS Apple Silicon, Metal)", 40423741 };
#elif JUCE_MAC
    return { base + "macos-x64-metal.tar.gz", "a3e082a554a0e2752aabb610dcd30971a4bd1145d5db1e6e41b9f03e26f58c82", "tgz", "audio.cpp v0.9.6 (macOS Intel, Metal)", 43083262 };
#else
    return { base + "ubuntu-x64-vulkan.tar.gz", "23cdb1b4466d65d6f03f105c9d84694c6a1616d4788592b3bf64fef1bd003d70", "tgz", "audio.cpp v0.9.6 (Linux, Vulkan+CPU)", 122264103 };
#endif
}

juce::String defaultBackend()
{
#if JUCE_MAC
    return "metal";
#else
    return "vulkan";
#endif
}

bool isWritable (const juce::File& dir)
{
    if (! dir.exists() && ! dir.createDirectory().wasOk()) return false;
    auto t = dir.getChildFile (".mbd_write_test");
    const bool ok = t.replaceWithText ("x");
    t.deleteFile();
    return ok;
}

Settings::Settings()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Music by DSK";
    o.folderName = "DSK Music/Music by DSK";
    o.filenameSuffix = ".settings";
    o.osxLibrarySubFolder = "Application Support";
    o.commonToAllUsers = false;
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    props = settingsOverrideFile() != juce::File() ? std::make_unique<juce::PropertiesFile> (settingsOverrideFile(), o) : std::make_unique<juce::PropertiesFile> (o);
}

juce::File Settings::dataDir() const
{
    if (settingsOverrideFile() != juce::File()) return settingsOverrideFile().getParentDirectory().getChildFile ("mbd-data");   // tests/screenshots never touch real user data
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("DSK Music").getChildFile ("Music by DSK");
}

juce::File Settings::suggestedModelsDir (juce::String* reason)
{
    // "Where the plugin is": climb out of the .vst3/.component/.app bundle, then use <that folder>/Music by DSK models.
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    juce::File f = exe.getParentDirectory();   // standalone / loose binary: its own folder
    for (auto d = exe; d != d.getParentDirectory(); d = d.getParentDirectory())   // plugin: the folder that holds the bundle
    {
        const auto n = d.getFileName();
        if (d.isDirectory() && (n.endsWithIgnoreCase (".vst3") || n.endsWithIgnoreCase (".component") || n.endsWithIgnoreCase (".app"))) { f = d.getParentDirectory(); break; }
    }
    auto here = f.getChildFile ("Music by DSK models");
    if (isWritable (here)) { if (reason) *reason = {}; return here; }
    if (reason) *reason = L ("La carpeta del plugin no permite escribir sin permisos de administrador; se propone una carpeta de usuario.",
                             "The plugin folder is not writable without administrator rights; a user folder is suggested instead.");
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("DSK Music").getChildFile ("Music by DSK").getChildFile ("models");
}

juce::File Settings::modelsDir() const
{
    const auto s = props->getValue ("modelsDir");
    return s.isNotEmpty() ? juce::File (s) : suggestedModelsDir();
}
void Settings::setModelsDir (const juce::File& f) { props->setValue ("modelsDir", f.getFullPathName()); props->saveIfNeeded(); }

juce::File Settings::outputDir() const
{
    const auto s = props->getValue ("outputDir");
    return s.isNotEmpty() ? juce::File (s)
                          : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("DSK Music").getChildFile ("Music by DSK");
}
void Settings::setOutputDir (const juce::File& f) { props->setValue ("outputDir", f.getFullPathName()); props->saveIfNeeded(); }

bool Settings::english() const
{
    const auto v = props->getValue ("lang");
    if (v.isNotEmpty()) return v == "en";
    return ! juce::SystemStats::getUserLanguage().startsWithIgnoreCase ("es");
}
void Settings::setEnglish (bool e) { props->setValue ("lang", e ? "en" : "es"); props->saveIfNeeded(); }

juce::String Settings::activeModel() const { return props->getValue ("activeModel"); }
void Settings::setActiveModel (const juce::String& id) { props->setValue ("activeModel", id); props->saveIfNeeded(); }
juce::String Settings::backendPref() const { auto v = props->getValue ("backend"); return v.isEmpty() ? "auto" : v; }
void Settings::setBackendPref (const juce::String& v) { props->setValue ("backend", v); props->saveIfNeeded(); }
bool Settings::gpuFailed (const juce::String& id) const { return props->getBoolValue ("gpuFailed_" + id, false); }
void Settings::setGpuFailed (const juce::String& id, bool b) { props->setValue ("gpuFailed_" + id, b); props->saveIfNeeded(); }

juce::File modelFolder (const Settings& s, const ModelSpec& m) { return s.modelsDir().getChildFile (m.id); }

juce::File modelPathArg (const Settings& s, const ModelSpec& m)
{
    return m.modelArg.isEmpty() ? modelFolder (s, m) : modelFolder (s, m).getChildFile (m.modelArg);
}

bool isModelInstalled (const Settings& s, const ModelSpec& m)
{
    if (testForceInstalled()) return true;
    for (auto& f : m.files)
    {
        const auto p = modelFolder (s, m).getChildFile (f.rel);
        if (! p.existsAsFile() || p.getSize() != f.size) return false;
    }
    return true;
}

juce::File workerExe (const Settings& s)
{
    auto dir = s.modelsDir().getChildFile ("worker");
#if JUCE_WINDOWS
    const juce::String name = "audiocpp_cli.exe";
#else
    const juce::String name = "audiocpp_cli";
#endif
    auto direct = dir.getChildFile (name);
    if (direct.existsAsFile()) return direct;
    auto found = dir.findChildFiles (juce::File::findFiles, true, name);
    return found.isEmpty() ? direct : found.getFirst();
}

bool isWorkerInstalled (const Settings& s) { return testForceInstalled() || workerExe (s).existsAsFile(); }
}
