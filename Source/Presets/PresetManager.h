#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters.h"

namespace greco
{
/** File format (XML, human readable):
      .grecopreset  -> <GrecoPreset formatVersion="1" name=".." category=".." author=".."><Param id=".." value=".."/>...</GrecoPreset>
      .grecobank    -> <GrecoBank name=".."> <GrecoPreset .../> <GrecoPreset .../> </GrecoBank>   */
struct PresetInfo
{
    juce::String name, category, author;
    bool factory = false;
    juce::File file;                       // user presets only
    std::shared_ptr<juce::XmlElement> xml; // always loaded (small)
};

class PresetManager : public juce::ChangeBroadcaster
{
public:
    explicit PresetManager (APVTS& apvts);

    static constexpr const char* kPresetExt = ".grecopreset";
    static constexpr const char* kBankExt   = ".grecobank";

    void rescan();
    const std::vector<PresetInfo>& all() const noexcept { return presets; }
    juce::StringArray getCategories() const;

    bool load (int index);
    void loadNext()     { step (1); }
    void loadPrevious() { step (-1); }
    void initPreset();
    void randomize();

    bool saveUser (const juce::String& name, const juce::String& category, const juce::String& author = {});
    int  importFiles (const juce::Array<juce::File>& files);   // returns number of presets imported
    bool exportPreset (int index, const juce::File& dest);
    bool exportBank (const juce::File& dest, bool userOnly, const juce::String& bankName = "GrecoBass Bank");
    bool deleteUser (int index);

    juce::File getUserFolder() const;
    juce::String getCurrentName() const     { return currentName; }
    juce::String getCurrentCategory() const { return currentCategory; }
    int getCurrentIndex() const;
    void setCurrent (const juce::String& n, const juce::String& c) { currentName = n; currentCategory = c; sendChangeMessage(); }

    /** Parameter ids present in a preset file but unknown to this build (for diagnostics/tests). */
    int lastUnknownCount() const noexcept { return unknownCount; }

private:
    std::unique_ptr<juce::XmlElement> snapshot (const juce::String& name, const juce::String& category, const juce::String& author);
    void apply (const juce::XmlElement& xml);
    void step (int delta);
    bool writeUserPreset (const juce::XmlElement& xml);
    static juce::String sanitise (const juce::String& s);

    APVTS& apvts;
    std::vector<PresetInfo> presets;
    juce::String currentName { "Init" }, currentCategory { "Init" };
    int unknownCount = 0;
};
}
