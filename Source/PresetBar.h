#pragma once
#include <JuceHeader.h>
#include "FactorySounds.h"

class PresetBar final : public juce::Component, private juce::Timer
{
public:
    static constexpr int height = 42;
    explicit PresetBar (juce::AudioProcessorValueTreeState& state) : params (state)
    {
        setLookAndFeel (&look);
        for (auto* button : { &menu, &saveAs, &folder, &save, &cancel })
        {
            button->setColour (juce::TextButton::buttonColourId, juce::Colour (0xff313336));
            button->setColour (juce::TextButton::textColourOffId, juce::Colour (0xfff4ecd9));
            addChildComponent (button);
        }
        for (auto* button : { &saveAs, &save })
        {
            button->setColour (juce::TextButton::buttonColourId, juce::Colour (0xffe7bd77));
            button->setColour (juce::TextButton::textColourOffId, juce::Colour (0xff1a1918));
        }
        addChildComponent (entry);
        entry.setTitle ("Preset name");
        entry.setInputRestrictions (60);
        entry.setTextToShowWhenEmpty ("Name your preset", juce::Colours::lightgrey);
        entry.onEscapeKey = cancel.onClick = [this] { editing (false); };
        entry.onReturnKey = save.onClick = [this]
        {
            auto result = store (directory(), entry.getText().trim());
            if (result.failed()) error (result.getErrorMessage());
            else editing (false);
        };
        saveAs.onClick = [this] { editing (true); };
        menu.onClick = [this] { choose(); };
        folder.onClick = [this]
        {
            auto dir = directory();
            if (dir.createDirectory().failed() || ! dir.startAsProcess())
                error ("Cannot open " + dir.getFullPathName());
        };
        notice.setColour (juce::Label::textColourId, juce::Colour (0xffffce90));
        notice.setJustificationType (juce::Justification::centred);
        notice.setInterceptsMouseClicks (false, false);
        addChildComponent (notice);
        editing (false);
        startTimerHz (4);
    }

    ~PresetBar() override { setLookAndFeel (nullptr); }
    std::function<void()> onRecall;

    void resized() override
    {
        auto row = getLocalBounds().withSizeKeepingCentre (juce::jmin (getWidth(), 732), height).reduced (12, 6);
        row.removeFromLeft (80);
        folder.setBounds (row.removeFromRight (76));
        cancel.setBounds (folder.getBounds());
        row.removeFromRight (7);
        saveAs.setBounds (row.removeFromRight (95));
        save.setBounds (saveAs.getBounds());
        row.removeFromRight (7);
        menu.setBounds (row);
        entry.setBounds (row);
        notice.setBounds (row);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff191a1c));
        g.setColour (juce::Colour (0xff535352));
        g.fillRect (0, 0, getWidth(), 1);
        g.setColour (juce::Colour (0xffe7bd77));
        g.setFont (juce::FontOptions (14.f, juce::Font::bold));
        g.drawText ("PRESETS", menu.getX() - 80, 0, 76, height, juce::Justification::centredLeft);
    }

    bool factory (size_t index)
    {
        if (index >= FactorySounds::bank.size()) return false;
        const auto& sound = FactorySounds::bank[index];
        auto controls = snapshot (true);
        for (auto& [id, value] : sound.values)
        {
            if (! controls.hasProperty (id)) return false;
            controls.getDynamicObject()->setProperty (id, value);
        }
        return recall (controls, sound.title);
    }

    juce::Result store (const juce::File& dir, const juce::String& title)
    {
        using namespace juce;
        if (title.isEmpty() || title.length() > 60 || title.endsWithChar ('.')
            || File::createLegalFileName (title) != title || title.containsAnyOf ("/\\:"))
            return Result::fail ("Use a valid file name");
        auto file = dir.getChildFile (title + ".json");
        if (file.exists()) return Result::fail ("Name already used. Choose another.");
        if (dir.createDirectory().failed()) return Result::fail ("Cannot create the preset folder");
        var doc (new DynamicObject());
        auto& obj = *doc.getDynamicObject();
        obj.setProperty ("donaldsonPreset", 1);
        obj.setProperty ("plugin", FactorySounds::key);
        obj.setProperty ("controls", snapshot (false));
        TemporaryFile temp (file);
        if (! temp.getFile().replaceWithText (JSON::toString (doc))
            || ! temp.getFile().moveFileTo (file))
            return Result::fail ("Cannot save preset. Check folder access.");
        remember (title);
        return Result::ok();
    }

    bool load (const juce::File& file)
    {
        if (file.getSize() > 256 * 1024) return false;
        auto doc = juce::JSON::parse (file);
        return doc["donaldsonPreset"].isInt() && int (doc["donaldsonPreset"]) == 1
            && doc["plugin"].toString() == FactorySounds::key
            && recall (doc["controls"], file.getFileNameWithoutExtension());
    }

private:
    static juce::File directory()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            .getChildFile ("Donaldson Audio").getChildFile ("Presets").getChildFile (FactorySounds::key);
    }

    // Use stable control IDs and native units, independent of the host and plug-in format.
    juce::var snapshot (bool defaults) const
    {
        juce::var values (new juce::DynamicObject());
        for (auto* base : params.processor.getParameters())
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
                if (params.getParameter (p->paramID) == p)
                    values.getDynamicObject()->setProperty (p->paramID,
                        p->convertFrom0to1 (defaults ? p->getDefaultValue() : p->getValue()));
        return values;
    }

    bool recall (const juce::var& controls, const juce::String& title)
    {
        auto* obj = controls.getDynamicObject();
        if (! obj || obj->getProperties().isEmpty()) return false;
        std::vector<std::pair<juce::RangedAudioParameter*, float>> changes;
        for (auto& item : obj->getProperties())
        {
            auto* p = params.getParameter (item.name.toString());
            auto& v = item.value;
            if (! p || ! (v.isDouble() || v.isInt() || v.isInt64())) return false;
            const auto raw = float (v);
            const auto& range = p->getNormalisableRange();
            if (! std::isfinite (raw) || raw < range.start || raw > range.end) return false;
            changes.emplace_back (p, p->convertTo0to1 (raw));
        }
        // Validate the whole file before changing anything in the host.
        for (auto& [param, value] : changes)
            if (param->getValue() != value)
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (value);
                param->endChangeGesture();
            }
        if (onRecall) onRecall();
        remember (title);
        return true;
    }

    void remember (const juce::String& title)
    {
        params.state.setProperty ("presetName", title, nullptr);
        timerCallback();
    }

    void timerCallback() override
    {
        auto name = params.state.getProperty ("presetName", "Choose a preset").toString();
        menu.setButtonText (name + juce::String::fromUTF8 ("    \xe2\x96\xbe"));
        if (notice.isVisible() && --ticks <= 0) notice.setVisible (false);
    }

    void editing (bool active)
    {
        notice.setVisible (false);
        for (auto* b : { &menu, &saveAs, &folder }) b->setVisible (! active);
        for (auto* b : { &save, &cancel }) b->setVisible (active);
        entry.setVisible (active);
        if (active)
        {
            entry.clear();
            entry.grabKeyboardFocus();
        }
        timerCallback();
    }

    void error (const juce::String& message)
    {
        notice.setColour (juce::Label::backgroundColourId, juce::Colour (0xff302519));
        notice.setText (message, juce::dontSendNotification);
        notice.setVisible (true);
        ticks = 10;
    }

    void choose()
    {
        using namespace juce;
        auto files = directory().findChildFiles (File::findFiles, false, "*.json");
        files.sort();
        PopupMenu list;
        int id = 0;
        list.addSectionHeader ("Factory");
        for (auto& s : FactorySounds::bank) list.addItem (++id, s.title);
        list.addSectionHeader ("My presets");
        if (files.isEmpty()) list.addItem (-1, "Use Save As to add a preset", false);
        for (auto& file : files) list.addItem (++id, file.getFileNameWithoutExtension());
        list.showMenuAsync (PopupMenu::Options().withTargetComponent (menu).withMinimumWidth (menu.getWidth())
                                .withDeletionCheck (*this),
            [safe = Component::SafePointer<PresetBar> (this), files] (int result)
            {
                if (! safe || result <= 0) return;
                int offset = result - 1 - int (FactorySounds::bank.size());
                if (! (offset < 0 ? safe->factory (size_t (result - 1)) : safe->load (files[offset])))
                    safe->error ("Cannot load this preset");
            });
    }

    juce::AudioProcessorValueTreeState& params;
    juce::LookAndFeel_V4 look;
    juce::TextButton menu, saveAs { "Save As..." }, folder { "Folder" }, save { "Save" }, cancel { "Cancel" };
    juce::TextEditor entry;
    juce::Label notice;
    int ticks = 0;
};
