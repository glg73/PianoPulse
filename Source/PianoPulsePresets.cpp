/*
    Created by Gianluigi Antonelli.

    Free software for creative, educational and research purposes,
    developed for audio, cinema and multimedia applications.

    Distributed under the GNU Affero General Public License.

    Copyright (C) 2026 Gianluigi Antonelli.
*/

#include "PianoPulsePresets.h"

namespace
{
    juce::String safePresetName(juce::String name)
    {
        name = name.trim();
        juce::String result;

        for (auto c : name)
        {
            if (juce::CharacterFunctions::isLetterOrDigit(c) || c == ' ' || c == '-' || c == '_' || c == '(' || c == ')')
                result << c;
            else
                result << '_';
        }

        while (result.contains("  "))
            result = result.replace("  ", " ");

        return result.trim().substring(0, 80);
    }

    juce::File presetDirectoryFor(const juce::String& name)
    {
        return PianoPulsePresetManager::getPresetsDirectory().getChildFile(safePresetName(name));
    }
}

juce::File PianoPulsePresetManager::getPresetsDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("GianluigiAntonelli")
        .getChildFile("PianoPulse")
        .getChildFile("Presets");
}

bool PianoPulsePresetManager::ensurePresetsDirectory()
{
    return getPresetsDirectory().createDirectory() || getPresetsDirectory().isDirectory();
}

juce::StringArray PianoPulsePresetManager::getPresetNames()
{
    juce::StringArray names;
    auto directory = getPresetsDirectory();
    if (! directory.isDirectory())
        return names;

    juce::Array<juce::File> folders;
    directory.findChildFiles(folders, juce::File::findDirectories, false);
    for (const auto& folder : folders)
        if (folder.getChildFile("Preset.xml").existsAsFile())
            names.add(folder.getFileName());

    names.sort(true);
    return names;
}

bool PianoPulsePresetManager::presetExists(const juce::String& name)
{
    const auto folderName = safePresetName(name);
    return ! folderName.isEmpty()
        && presetDirectoryFor(folderName).getChildFile("Preset.xml").existsAsFile();
}

bool PianoPulsePresetManager::savePreset(const juce::String& name,
                                         APVTS& state,
                                         const juce::File& impulseFile)
{
    const auto folderName = safePresetName(name);
    if (folderName.isEmpty() || ! impulseFile.existsAsFile() || ! ensurePresetsDirectory())
        return false;

    auto folder = presetDirectoryFor(folderName);
    if (! folder.createDirectory() && ! folder.isDirectory())
        return false;

    auto impulseDestination = folder.getChildFile("Impulse.wav");
    if (impulseDestination.existsAsFile())
        impulseDestination.deleteFile();
    if (! impulseFile.copyFileTo(impulseDestination))
        return false;

    auto tree = state.copyState();
    tree.removeProperty("CurrentFile", nullptr);
    auto stateXml = tree.createXml();
    if (stateXml == nullptr)
        return false;

    juce::XmlElement root("PianoPulsePreset");
    root.setAttribute("name", folderName);
    root.setAttribute("version", "1");
    root.addChildElement(stateXml.release());

    auto impulse = std::make_unique<juce::XmlElement>("Impulse");
    impulse->setAttribute("file", "Impulse.wav");
    root.addChildElement(impulse.release());
    return root.writeTo(folder.getChildFile("Preset.xml"));
}

bool PianoPulsePresetManager::loadPreset(const juce::String& name,
                                         APVTS& state,
                                         juce::File& impulseFile)
{
    auto folder = presetDirectoryFor(name);
    auto config = folder.getChildFile("Preset.xml");
    if (! config.existsAsFile())
        return false;

    std::unique_ptr<juce::XmlElement> root(juce::XmlDocument::parse(config));
    if (root == nullptr || ! root->hasTagName("PianoPulsePreset"))
        return false;

    auto* stateXml = root->getChildByName("Parameters");
    if (stateXml == nullptr)
        return false;

    auto tree = juce::ValueTree::fromXml(*stateXml);
    if (! tree.isValid())
        return false;

    auto impulseName = root->getChildByName("Impulse") != nullptr
        ? root->getChildByName("Impulse")->getStringAttribute("file", "Impulse.wav")
        : "Impulse.wav";
    auto candidate = folder.getChildFile(impulseName);
    if (! candidate.existsAsFile())
        return false;

    state.replaceState(tree);
    impulseFile = candidate;
    return true;
}
