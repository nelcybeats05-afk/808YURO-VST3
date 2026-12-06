#include "PluginEditor.h"
#include <BinaryData.h>

YuroExactProcessorEditor::YuroExactProcessorEditor(YuroExactProcessor& p)
    : AudioProcessorEditor(&p), processor(p),
      browser(juce::WebBrowserComponent::Options{}
          .withBackend(juce::WebBrowserComponent::Options::Backend::webview2)
          .withWinWebView2Options(juce::WebBrowserComponent::Options::WinWebView2{}
              .withUserDataFolder(juce::File::getSpecialLocation(juce::File::tempDirectory)
                                  .getChildFile("808YURO_WebView2")))
          .withNativeIntegrationEnabled(true)
          .withEventListener("808yuro_capture_arm", [this](const juce::var&) { processor.armCapture(); })
          .withEventListener("808yuro_capture_stop", [this](const juce::var&) { processor.stopCapture(); })
          .withEventListener("808yuro_drag_export", [this](const juce::var& v)
          {
              if (!v.isObject()) return;
              auto* o = v.getDynamicObject();
              if (o == nullptr) return;
              const auto encoded = o->getProperty("base64").toString();
              if (encoded.isEmpty()) return;
              juce::MemoryOutputStream decoded;
              if (!juce::Base64::convertFromBase64(decoded, encoded)) return;
              auto name = o->getProperty("name").toString();
              name = juce::File::createLegalFileName(name);
              if (name.isEmpty()) name = "808YURO-Effect.wav";
              auto file = juce::File::getSpecialLocation(juce::File::tempDirectory)
                              .getNonexistentChildFile("808YURO-Export", ".wav");
              if (!file.replaceWithData(decoded.getData(), decoded.getDataSize())) return;
              juce::StringArray files; files.add(file.getFullPathName());
              juce::DragAndDropContainer::performExternalDragDropOfFiles(files, false, this, [file]() {});
          })
          .withEventListener("808yuro_params", [this](const juce::var& v)
          {
              if (!v.isObject()) return;
              auto* o = v.getDynamicObject();
              if (o == nullptr) return;
              const int effect = juce::jlimit(0, 10, (int)o->getProperty("effect"));
              const int style  = juce::jlimit(0, 3, (int)o->getProperty("style"));
              const int grid   = juce::jlimit(0, 1, (int)o->getProperty("grid"));
              const double bpm = juce::jlimit(40.0, 240.0, (double)o->getProperty("bpm"));
              const float amount = juce::jlimit(0.0f, 1.0f, (float)o->getProperty("amount"));
              const int mode = juce::jlimit(0, 2, (int)o->getProperty("view"));
              const float reverb = juce::jlimit(0.0f, 1.0f, (float)o->getProperty("reverb"));
              const float delay = juce::jlimit(0.0f, 1.0f, (float)o->getProperty("delay"));
              const float width = juce::jlimit(0.0f, 2.0f, (float)o->getProperty("width"));
              const float mix = juce::jlimit(0.0f, 1.0f, (float)o->getProperty("mix"));

              if (auto* q = processor.apvts.getParameter("effect")) q->setValueNotifyingHost(effect / 10.0f);
              if (auto* q = processor.apvts.getParameter("style")) q->setValueNotifyingHost(style / 3.0f);
              if (auto* q = processor.apvts.getParameter("grid")) q->setValueNotifyingHost((float)grid);
              if (auto* q = processor.apvts.getParameter("mode")) q->setValueNotifyingHost(mode / 2.0f);
              if (auto* q = processor.apvts.getParameter("amount")) q->setValueNotifyingHost(amount);
              if (auto* q = processor.apvts.getParameter("bpm")) q->setValueNotifyingHost((float)((bpm - 40.0) / 200.0));
              if (auto* q = processor.apvts.getParameter("reverb")) q->setValueNotifyingHost(reverb);
              if (auto* q = processor.apvts.getParameter("delay")) q->setValueNotifyingHost(delay);
              if (auto* q = processor.apvts.getParameter("width")) q->setValueNotifyingHost(width / 2.0f);
              if (auto* q = processor.apvts.getParameter("mix")) q->setValueNotifyingHost(mix);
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
