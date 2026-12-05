#include "PresetManager.h"
#include "BinaryData.h"

namespace greco
{
PresetManager::PresetManager (APVTS& a) : apvts (a) { rescan(); }

juce::File PresetManager::getUserFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Audio/Presets/GrecoPlugin/GrecoBass");
}

juce::String PresetManager::sanitise (const juce::String& s)
{
    auto t = juce::File::createLegalFileName (s.trim());
    return t.isEmpty() ? juce::String ("Untitled") : t;
}

void PresetManager::rescan()
{
    presets.clear();

    auto add = [&] (const juce::XmlElement& e, bool factory, const juce::File& f)
    {
        if (! e.hasTagName ("GrecoPreset")) return;
        PresetInfo p;
        p.name = e.getStringAttribute ("name", f.getFileNameWithoutExtension());
        p.category = e.getStringAttribute ("category", "User");
        p.author = e.getStringAttribute ("author");
        p.factory = factory; p.file = f;
        p.xml = std::make_shared<juce::XmlElement> (e);
        presets.push_back (std::move (p));
    };

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        int size = 0;
        const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
        if (data == nullptr) continue;
        if (auto xml = juce::XmlDocument::parse (juce::String::fromUTF8 (data, size))) add (*xml, true, {});
    }

    auto folder = getUserFolder();
    if (folder.isDirectory())
        for (auto& f : folder.findChildFiles (juce::File::findFiles, true, juce::String ("*") + kPresetExt))
            if (auto xml = juce::XmlDocument::parse (f)) add (*xml, false, f);

    std::stable_sort (presets.begin(), presets.end(), [] (const PresetInfo& a, const PresetInfo& b)
    {
        if (a.factory != b.factory) return a.factory;
        const int c = a.category.compareNatural (b.category);
        return c != 0 ? c < 0 : a.name.compareNatural (b.name) < 0;
    });
    sendChangeMessage();
}

juce::StringArray PresetManager::getCategories() const
{
    juce::StringArray cats;
    for (auto& p : presets) cats.addIfNotAlreadyThere (p.category);
    cats.sortNatural();
    return cats;
}

int PresetManager::getCurrentIndex() const
{
    for (size_t i = 0; i < presets.size(); ++i)
        if (presets[i].name == currentName && presets[i].category == currentCategory) return (int) i;
    return -1;
}

void PresetManager::apply (const juce::XmlElement& xml)
{
    unknownCount = 0;
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());

    for (auto* e : xml.getChildWithTagNameIterator ("Param"))
    {
        if (auto* p = apvts.getParameter (e->getStringAttribute ("id")))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) e->getDoubleAttribute ("value")));
        else
            ++unknownCount;
    }
}

bool PresetManager::load (int index)
{
    if (index < 0 || index >= (int) presets.size()) return false;
    auto& p = presets[(size_t) index];
    apply (*p.xml);
    currentName = p.name; currentCategory = p.category;
    sendChangeMessage();
    return true;
}

void PresetManager::step (int delta)
{
    if (presets.empty()) return;
    int i = getCurrentIndex();
    i = i < 0 ? (delta > 0 ? 0 : (int) presets.size() - 1) : (i + delta + (int) presets.size()) % (int) presets.size();
    load (i);
}

void PresetManager::initPreset()
{
    juce::XmlElement empty ("GrecoPreset");
    apply (empty);
    currentName = "Init"; currentCategory = "Init";
    sendChangeMessage();
}

std::unique_ptr<juce::XmlElement> PresetManager::snapshot (const juce::String& name, const juce::String& category, const juce::String& author)
{
    auto xml = std::make_unique<juce::XmlElement> ("GrecoPreset");
    xml->setAttribute ("formatVersion", 1);
    xml->setAttribute ("plugin", "GrecoBass");
    xml->setAttribute ("name", name);
    xml->setAttribute ("category", category);
    xml->setAttribute ("author", author);
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
        {
            auto* e = xml->createNewChildElement ("Param");
            e->setAttribute ("id", rp->paramID);
            e->setAttribute ("value", (double) rp->convertFrom0to1 (rp->getValue()));
        }
    return xml;
}

bool PresetManager::writeUserPreset (const juce::XmlElement& xml)
{
    auto cat = sanitise (xml.getStringAttribute ("category", "User"));
    auto dir = getUserFolder().getChildFile (cat);
    if (! dir.createDirectory()) return false;
    auto f = dir.getChildFile (sanitise (xml.getStringAttribute ("name")) + kPresetExt);
    return xml.writeTo (f);
}

bool PresetManager::saveUser (const juce::String& name, const juce::String& category, const juce::String& author)
{
    auto cat = category.trim().isEmpty() ? juce::String ("User") : category.trim();
    auto xml = snapshot (name.trim(), cat, author);
    if (! writeUserPreset (*xml)) return false;
    currentName = name.trim(); currentCategory = cat;
    rescan();
    return true;
}

int PresetManager::importFiles (const juce::Array<juce::File>& files)
{
    int count = 0;
    for (auto& f : files)
    {
        auto xml = juce::XmlDocument::parse (f);
        if (xml == nullptr) continue;
        if (xml->hasTagName ("GrecoPreset"))
        {
            if (writeUserPreset (*xml)) ++count;
        }
        else if (xml->hasTagName ("GrecoBank"))
        {
            for (auto* e : xml->getChildWithTagNameIterator ("GrecoPreset"))
                if (writeUserPreset (*e)) ++count;
        }
    }
    rescan();
    return count;
}

bool PresetManager::exportPreset (int index, const juce::File& dest)
{
    if (index < 0 || index >= (int) presets.size()) return false;
    return presets[(size_t) index].xml->writeTo (dest.withFileExtension (kPresetExt));
}

bool PresetManager::exportBank (const juce::File& dest, bool userOnly, const juce::String& bankName)
{
    juce::XmlElement bank ("GrecoBank");
    bank.setAttribute ("name", bankName);
    bank.setAttribute ("formatVersion", 1);
    for (auto& p : presets)
        if (! (userOnly && p.factory)) bank.addChildElement (new juce::XmlElement (*p.xml));
    return bank.writeTo (dest.withFileExtension (kBankExt));
}

bool PresetManager::deleteUser (int index)
{
    if (index < 0 || index >= (int) presets.size()) return false;
    auto& p = presets[(size_t) index];
    if (p.factory || ! p.file.existsAsFile()) return false;
    const bool ok = p.file.moveToTrash() || p.file.deleteFile();
    rescan();
    return ok;
}

void PresetManager::randomize()
{
    static const struct { const char* id; float lo, hi; } ranges[] = {
        { "o1_wave", 0, 1 }, { "o2_wave", 0, 1 }, { "o2_level", 0.3f, 1 }, { "o2_fine", 0.45f, 0.62f }, { "uni_voices", 0, 1 },
        { "uni_detune", 0.05f, 0.7f }, { "uni_spread", 0.2f, 1 }, { "fm_amt", 0, 0.35f }, { "sub_level", 0, 0.7f },
        { "f_type", 0, 0.5f }, { "f_cut", 0.25f, 0.8f }, { "f_res", 0, 0.6f }, { "f_env", 0.4f, 0.9f }, { "f_dec", 0.2f, 0.8f },
        { "f_drive", 0, 0.5f }, { "lfo1_dest", 0, 1 }, { "lfo1_depth", 0, 0.6f }, { "lfo1_rate", 0.2f, 0.8f },
        { "da_on", 0.6f, 1 }, { "da_type", 0, 1 }, { "da_drive", 0.1f, 0.6f }, { "da_shape", 0, 1 }, { "da_mix", 0.4f, 1 },
        { "penv_amt", 0.5f, 0.7f }, { "penv_decay", 0.2f, 0.6f } };
    juce::Random rnd;
    for (auto& r : ranges)
        if (auto* p = apvts.getParameter (r.id))
            p->setValueNotifyingHost (r.lo + rnd.nextFloat() * (r.hi - r.lo));
    currentName = "Randomized"; currentCategory = "Init";
    sendChangeMessage();
}
}
