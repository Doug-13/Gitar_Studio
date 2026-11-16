#include <JuceHeader.h>
#include "MainComponent.h"

class GuitarStudioApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Guitar Studio"; }
    const juce::String getApplicationVersion() override { return "0.3.0"; }
    bool moreThanOneInstanceAllowed() override { return true; }
    void initialise (const juce::String&) override
    {
        mainWindow = std::make_unique<MainWindow> (getApplicationName());
    }
    void shutdown() override { mainWindow.reset(); }
    void systemRequestedQuit() override { quit(); }
private:
    class MainWindow final : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (const juce::String& name)
          : DocumentWindow (name, juce::Colour::fromRGB (22, 24, 31), allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            centreWithSize (1240, 850);
            setResizable (true, true);
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<MainWindow> mainWindow;
};
START_JUCE_APPLICATION (GuitarStudioApplication)
