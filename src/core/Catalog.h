#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include "../Lang.h"

// Model catalog, the audio.cpp worker (Apache-2.0) and the settings shared by plugin + standalone.
namespace gx
{
struct FileSpec
{
    juce::String url, rel, sha256;
    juce::int64 size = 0;
};

struct ModelSpec
{
    juce::String id, family, tier;          // tier: "light" | "quality"
    const char* nameEs; const char* nameEn;
    const char* descEs; const char* descEn;
    const char* licence;
    std::vector<FileSpec> files;
    juce::String modelArg;                  // path under <models>/<id>/ passed to --model ("" = the folder itself)
    double diskGB, ramGB, vramGB;           // vramGB = what a GPU needs to run it fully on the GPU
    double cpuSlowdown, gpuSlowdown;        // seconds of compute per second of music (i5-9400F CPU / GTX 1650 4 GB; * = estimate, not measured)
    bool vocals;                            // can sing lyrics
    int maxSeconds;
};

struct WorkerSpec { juce::String url, sha256, archive, label; juce::int64 size = 0; };

const std::vector<ModelSpec>& catalog();
const ModelSpec* findModel (const juce::String& id);
WorkerSpec workerSpec();
juce::String defaultBackend();              // vulkan | metal

// Test/screenshot hooks (MusicTool only): a private settings file and a way to pretend models are installed.
inline juce::File& settingsOverrideFile() { static juce::File f; return f; }
inline bool& testForceInstalled() { static bool b = false; return b; }

class Settings
{
public:
    Settings();
    juce::PropertiesFile& file() { return *props; }
    void resetAll() { props->clear(); props->saveIfNeeded(); }   // back to first-run defaults (models and prompts on disk are kept)
    juce::File dataDir() const;
    juce::File modelsDir() const;
    void setModelsDir (const juce::File&);
    static juce::File suggestedModelsDir (juce::String* reason = nullptr);   // next to the plugin if writable, else AppData
    juce::File outputDir() const;           // generated clips
    void setOutputDir (const juce::File&);
    bool english() const;
    void setEnglish (bool);
    juce::String activeModel() const;
    void setActiveModel (const juce::String&);
    juce::String backendPref() const;       // auto | gpu | cpu
    void setBackendPref (const juce::String&);
    bool gpuFailed (const juce::String& id) const;
    void setGpuFailed (const juce::String& id, bool);
private:
    std::unique_ptr<juce::PropertiesFile> props;
};

bool isWritable (const juce::File& dir);
juce::File modelFolder (const Settings&, const ModelSpec&);
bool isModelInstalled (const Settings&, const ModelSpec&);
juce::File modelPathArg (const Settings&, const ModelSpec&);
juce::File workerExe (const Settings&);     // may not exist yet
bool isWorkerInstalled (const Settings&);
}
