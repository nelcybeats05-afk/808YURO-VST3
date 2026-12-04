#include "PluginEditor.h"
#include <BinaryData.h>

YuroExactProcessorEditor::YuroExactProcessorEditor(YuroExactProcessor& p)
    : AudioProcessorEditor(&p), processor(p),
      browser(juce::WebBrowserComponent::Options{}
          .withNativeIntegrationEnabled(true)
          .withEventListener("808yuro_capture_arm", [this](const juce::var&) { processor.armCapture(); })
          .withEventListener("808yuro_capture_stop", [this](const juce::var&) { processor.stopCapture(); })
          .withEventListener("808yuro_params", [this](const juce::var& v)
          {
              if (!v.isObject()) return;
              auto* o = v.getDynamicObject();
              if (o == nullptr) return;
              const int effect = juce::jlimit(0, 15, (int)o->getProperty("effect"));
              const int style  = juce::jlimit(0, 3, (int)o->getProperty("style"));
              const int grid   = juce::jlimit(0, 1, (int)o->getProperty("grid"));
              const double bpm = juce::jlimit(40.0, 240.0, (double)o->getProperty("bpm"));
              const float amount = juce::jlimit(0.0f, 1.0f, (float)o->getProperty("amount"));
              const float reverb = juce::jlimit(0.0f, 1.0f, (float)o->getProperty("reverb"));
              const float delay = juce::jlimit(0.0f, 1.0f, (float)o->getProperty("delay"));
              const float width = juce::jlimit(0.0f, 1.0f, (float)o->getProperty("width"));
              const int mode = juce::jlimit(0, 2, (int)o->getProperty("view"));

              if (auto* q = processor.apvts.getParameter("effect")) q->setValueNotifyingHost(effect / 15.0f);
              if (auto* q = processor.apvts.getParameter("style")) q->setValueNotifyingHost(style / 3.0f);
              if (auto* q = processor.apvts.getParameter("grid")) q->setValueNotifyingHost((float)grid);
              if (auto* q = processor.apvts.getParameter("mode")) q->setValueNotifyingHost(mode / 2.0f);
              if (auto* q = processor.apvts.getParameter("amount")) q->setValueNotifyingHost(amount);
              if (auto* q = processor.apvts.getParameter("reverb")) q->setValueNotifyingHost(reverb);
              if (auto* q = processor.apvts.getParameter("delayWet")) q->setValueNotifyingHost(delay);
              if (auto* q = processor.apvts.getParameter("width")) q->setValueNotifyingHost(width);
              if (auto* q = processor.apvts.getParameter("bpm")) q->setValueNotifyingHost((float)((bpm - 40.0) / 200.0));
          })
          .withResourceProvider([](const juce::String& path) -> std::optional<juce::WebBrowserComponent::Resource>
          {
              if (path == "/" || path == "/index.html")
              {
                  juce::WebBrowserComponent::Resource r;
                  r.mimeType = "text/html";
                  const auto* begin = reinterpret_cast<const std::byte*>(BinaryData::index_html);
                  const auto* end = begin + BinaryData::index_htmlSize;
                  r.data.assign(begin, end);
                  return r;
              }
              return std::nullopt;
          }))
{
    setResizable(false, false);
    setSize(1120, 860);
    addAndMakeVisible(browser);
    browser.goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
    startTimerHz(5);
}

void YuroExactProcessorEditor::resized()
{
    browser.setBounds(getLocalBounds());
}

void YuroExactProcessorEditor::timerCallback() {
    if (!processor.captureReady()) return;
    const auto file=processor.writeCapturedWav();
    if(!file.existsAsFile()) return;
    juce::MemoryBlock bytes;
    if(!file.loadFileAsData(bytes)) return;
    const auto b64=juce::Base64::toBase64(bytes.getData(), bytes.getSize());
    browser.evaluateJavascript("window.yuroReceiveCapture && window.yuroReceiveCapture('" + b64 + "');");
    file.deleteFile();
}
