#include "PluginEditor.h"
#include <iostream>

int main()
{
    using namespace juce;
    ScopedJuceInitialiser_GUI gui;
    auto make = []
    {
        std::unique_ptr<AudioProcessor> p (createPluginFilter());
        p->prepareToPlay (48000, 256);
        return p;
    };
    auto bar = [] (AudioProcessorEditor& editor) -> PresetBar*
    {
        for (auto* child : editor.getChildren())
            if (auto* presets = dynamic_cast<PresetBar*> (child)) return presets;
        return nullptr;
    };
    auto a = make(), b = make();
    std::unique_ptr<AudioProcessorEditor> first (a->createEditor()), second (b->createEditor());
    auto* writer = bar (*first);
    auto* reader = bar (*second);
    if (! writer || ! reader || ! writer->isVisible() || writer->getBottom() != first->getHeight()) return 1;

    for (size_t i = 0; i < FactorySounds::bank.size(); ++i)
        if (! writer->factory (i)) { std::cerr << "Bad factory " << i << '\n'; return 2; }

    TemporaryFile file (".json");
    auto dest = file.getFile();
    const auto name = dest.getFileNameWithoutExtension();
    if (writer->store (dest.getParentDirectory(), "../bad").wasOk()
        || writer->store (dest.getParentDirectory(), name).failed()
        || writer->store (dest.getParentDirectory(), name).wasOk()
        || ! reader->load (dest)) return 3;

    auto same = [&]
    {
        for (int i = 0; i < a->getParameters().size(); ++i)
            if (std::abs (a->getParameters()[i]->getValue() - b->getParameters()[i]->getValue()) > .0001f)
                return false;
        return true;
    };
    if (! same()) return 4;
    auto wrong = JSON::parse (dest);
    wrong.getDynamicObject()->setProperty ("plugin", "Other");
    if (! dest.replaceWithText (JSON::toString (wrong)) || reader->load (dest)) return 5;
    wrong.getDynamicObject()->setProperty ("plugin", FactorySounds::key);
    wrong["controls"].getDynamicObject()->setProperty ("invalid", 100);
    if (! writer->factory (0) || same() || ! dest.replaceWithText (JSON::toString (wrong)) || reader->load (dest) || same()) return 6;

    first->setVisible (true);
    auto image = first->createComponentSnapshot (first->getLocalBounds());
    auto path = File::getCurrentWorkingDirectory().getChildFile (String (FactorySounds::key) + ".png");
    FileOutputStream out (path);
    if (! out.openedOk() || ! out.setPosition (0) || out.truncate().failed() || ! PNGImageFormat().writeImageToStream (image, out)) return 7;
    std::cout << FactorySounds::key << " passed " << FactorySounds::bank.size() << " factory sounds and "
              << a->getParameters().size() << " parameters across two instances\n";
}
