#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
YuroExactProcessor::YuroExactProcessor()
: AudioProcessor(BusesProperties().withInput("Input",juce::AudioChannelSet::stereo(),true).withOutput("Output",juce::AudioChannelSet::stereo(),true)),
  apvts(*this,nullptr,"PARAMETERS",createParams()) {}
juce::AudioProcessorValueTreeState::ParameterLayout YuroExactProcessor::createParams(){
 std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
 p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("amount",1),"Amount",juce::NormalisableRange<float>(0.f,1.f,.001f),.65f));
 p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("reverb",1),"Reverb",juce::NormalisableRange<float>(0.f,1.f,.001f),.28f));
 p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("delayWet",1),"Delay",juce::NormalisableRange<float>(0.f,1.f,.001f),.22f));
 p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("width",1),"Width",juce::NormalisableRange<float>(0.f,1.f,.001f),.65f));
 p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("effect",1),"Effect",juce::StringArray{"GHOST VERB","ECHO STAIRS","PITCH LIFT","FILTER OPEN","STUTTER GUN","CRUSH CLIMB","GHOST SWELL","DROP CUT","ECHO RUN","STUTTER CUT","TAPE STOP","AIRLOCK","WIDE VOID","GLASS LIFT","NIGHT SHIFT","DEEP DIVE"},0));
 p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("style",1),"Style",juce::StringArray{"CLASSIC","PHONE","CHORUS","TREMOLO"},0));
 p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("grid",1),"Grid",juce::StringArray{"1/8","1/16"},0));
 p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("bpm",1),"BPM",juce::NormalisableRange<float>(40.f,240.f,1.f),120.f));
 p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("mode",1),"Mode",juce::StringArray{"FX","RAW","LISTEN"},0));
 return {p.begin(),p.end()};
}
void YuroExactProcessor::prepareToPlay(double s,int block){
 sr=s;
 captureState.store(0);
 capturedAudio.setSize(2, (int)(s * 90.0), false, true, false);
 capturedFrames=0; quietFrames=0;juce::dsp::ProcessSpec spec{s,(juce::uint32)block,2};delay.prepare(spec);delay.reset();delay.setMaximumDelayInSamples((int)(s*1.5));
 overlayDelay.prepare(spec); overlayDelay.reset(); overlayDelay.setMaximumDelayInSamples((int)(s*1.5));
 reverb.reset();lpL.prepare(spec);lpR.prepare(spec);hpL.prepare(spec);hpR.prepare(spec);lpL.reset();lpR.reset();hpL.reset();hpR.reset();}
void YuroExactProcessor::releaseResources(){delay.reset();overlayDelay.reset();reverb.reset();lpL.reset();lpR.reset();hpL.reset();hpR.reset();}
bool YuroExactProcessor::isBusesLayoutSupported(const BusesLayout& x) const {auto in=x.getMainInputChannelSet(),out=x.getMainOutputChannelSet();return in==out&&(out==juce::AudioChannelSet::mono()||out==juce::AudioChannelSet::stereo());}
void YuroExactProcessor::processBlock(juce::AudioBuffer<float>& b,juce::MidiBuffer&){
 // Copy the incoming dry mixer signal BEFORE applying the live effect.
 // No allocation, file access, locks or UI calls on the audio thread.
 const int state = captureState.load(std::memory_order_acquire);
 if (state == 1 || state == 2) {
   const int frames = b.getNumSamples();
   float peak = 0.0f;
   for (int c=0;c<b.getNumChannels();++c)
     peak = juce::jmax(peak, b.getMagnitude(c,0,frames));
   const bool audible = peak > 0.0015f;
   if (state == 1) { capturedFrames=0; quietFrames=0; captureState.store(2); }
   if (captureState.load() == 2) {
     const int count=juce::jmin(frames, capturedAudio.getNumSamples()-capturedFrames);
     if(count>0) {
       for(int c=0;c<2;++c)
         capturedAudio.copyFrom(c,capturedFrames,b,juce::jmin(c,b.getNumChannels()-1),0,count);
       capturedFrames+=count;
     }
     quietFrames = audible ? 0 : quietFrames + frames;
     if (capturedFrames >= capturedAudio.getNumSamples())
       captureState.store(3, std::memory_order_release);
   }
 }
 const float a=apvts.getRawParameterValue("amount")->load(); const int e=(int)apvts.getRawParameterValue("effect")->load(); const int st=(int)apvts.getRawParameterValue("style")->load(); const int gr=(int)apvts.getRawParameterValue("grid")->load(); const float bpm=apvts.getRawParameterValue("bpm")->load(); const int mode=(int)apvts.getRawParameterValue("mode")->load();
 const float rv=apvts.getRawParameterValue("reverb")->load();
 const float dv=apvts.getRawParameterValue("delayWet")->load();
 const float wd=apvts.getRawParameterValue("width")->load();
 const int n=b.getNumSamples(); const int ch=b.getNumChannels();
 const float beat = 60.0f / juce::jmax(40.0f, bpm);
const float grid = beat * (gr == 0 ? 0.5f : 0.25f);
 lpL.coefficients=juce::dsp::IIR::Coefficients<float>::makeLowPass(sr,700.f+11000.f*a); lpR.coefficients=lpL.coefficients;
 hpL.coefficients=juce::dsp::IIR::Coefficients<float>::makeHighPass(sr,350.f); hpR.coefficients=hpL.coefficients;
 for(int i=0;i<n;++i){float lfo=.5f+.5f*std::sin(juce::MathConstants<float>::twoPi*i/(sr*juce::jmax(.001f,grid)));
  for(int c=0;c<ch;++c){auto*d=b.getWritePointer(c);float dry=d[i],w=dry;int d1=(int)(sr*.09),d2=(int)(sr*.18),d3=(int)(sr*.36);
   if(e==0||e==6){float x=delay.popSample(c,(float)d1),y=delay.popSample(c,(float)d2),z=delay.popSample(c,(float)d3);delay.pushSample(c,dry);w=dry*(1-.35f*a)+(x*.55f+y*.32f+z*.18f)*a;}
   else if(e==1||e==8){float x=delay.popSample(c,(float)d1),y=delay.popSample(c,(float)d2),z=delay.popSample(c,(float)d3);delay.pushSample(c,dry);w=dry+(x*.46f+y*.27f+z*.14f)*a;}
   else if(e==2){w=std::tanh(dry*(1.f+5.f*a))*.72f;}
   else if(e==3){w=c==0?lpL.processSample(dry):lpR.processSample(dry);}
   else if(e==4||e==9){int per=juce::jmax(32,(int)(sr*grid));int on=juce::jmax(1,(int)(per*(.18f+.70f*(1-a))));w=(i%per)<on?dry:0.f;}
   else if(e==5){float bits=4.f+12.f*(1.f-a),steps=std::pow(2.f,bits);w=std::round(dry*steps)/steps;}
   else if(e==7){int per=juce::jmax(32,(int)(sr*grid*2));int pos=i%per;int fade=(int)(per*.62f);float g=pos<fade?1.f:1.f-(float)(pos-fade)/juce::jmax(1,per-fade);w=dry*g;}
   else if(e==10){float u=(float)i/juce::jmax(1,n-1);w=dry*juce::jmax(.04f,1.f-a*u);}
   else if(e==11){ // AIRLOCK: bright, soft saturation
     const float bright = c==0 ? hpL.processSample(dry) : hpR.processSample(dry);
     w = std::tanh((dry + bright * (1.5f * a)) * (1.0f + 2.0f*a));
   }
   else if(e==12){ // WIDE VOID: modulated stereo delay texture
     const float modDelay = (float)(sr * (0.012f + 0.008f * std::sin(i * 0.0017f)));
     const float tap = delay.popSample(c, modDelay);
     delay.pushSample(c, dry);
     w = dry * (1.0f - 0.25f*a) + tap * (0.35f*a);
   }
   else if(e==13){ // GLASS LIFT: resonant-feeling bright lift
     const float bright = c==0 ? hpL.processSample(dry) : hpR.processSample(dry);
     w = std::tanh(dry + bright * (2.8f*a));
   }
   else if(e==14){ // NIGHT SHIFT: dark low-pass tone
     w = c==0 ? lpL.processSample(dry) : lpR.processSample(dry);
   }
   else if(e==15){ // DEEP DIVE: low-pass plus soft sub emphasis
     const float low = c==0 ? lpL.processSample(dry) : lpR.processSample(dry);
     w = low * (1.0f + 0.35f*a);
   }
   if(st==1){w=c==0?hpL.processSample(w):hpR.processSample(w);w=c==0?lpL.processSample(w):lpR.processSample(w);w*=1.2f;}
   else if(st==2){float mod=sr*(.012f+.006f*std::sin(i*.002f));float q=delay.popSample(c,mod);delay.pushSample(c,dry);w=w*.8f+q*.32f;}
   else if(st==3)w*=.55f+.45f*lfo;
   float out=(mode==1)?dry:(mode==2?w:(dry*(1-a)+w*a)); d[i]=juce::jlimit(-1.f,1.f,out);
  }
 }
 // Independent master reverb and tempo-synced echo controls.
 juce::dsp::Reverb::Parameters rp;
 rp.roomSize = 0.25f + rv * 0.72f; rp.damping = 0.35f; rp.wetLevel = rv * 0.45f;
 rp.dryLevel = 1.0f - rv * 0.18f; rp.width = wd; rp.freezeMode = 0.0f;
 reverb.setParameters(rp);
 if (rv > 0.001f) reverb.process(juce::dsp::ProcessContextReplacing<float>(
     juce::dsp::AudioBlock<float>(b)));
 if (dv > 0.001f) {
   const float dSamples = (float)(sr * (60.0 / juce::jmax(40.0f,bpm)) * (gr == 0 ? 0.5f : 0.25f));
   for (int i=0;i<n;++i) for(int c=0;c<ch;++c) {
     const float dry=b.getSample(c,i);
     const float echo=overlayDelay.popSample(c,dSamples);
     overlayDelay.pushSample(c,dry + echo * dv * 0.42f);
     b.setSample(c,i,juce::jlimit(-1.0f,1.0f,dry + echo * dv));
   }
 }
 // Stereo width control using a stable mid/side transform. Mono remains untouched.
 if (ch >= 2 && std::abs(wd - 0.5f) > 0.001f) {
   const float widthScale = wd * 2.0f;
   for (int i=0; i<n; ++i) {
     const float l = b.getSample(0,i), r = b.getSample(1,i);
     const float mid = 0.5f * (l+r), side = 0.5f * (l-r) * widthScale;
     b.setSample(0,i,juce::jlimit(-1.0f,1.0f,mid+side));
     b.setSample(1,i,juce::jlimit(-1.0f,1.0f,mid-side));
   }
 }
}
juce::AudioProcessorEditor* YuroExactProcessor::createEditor(){return new YuroExactProcessorEditor(*this);} 
void YuroExactProcessor::getStateInformation(juce::MemoryBlock& d){if(auto x=apvts.copyState().createXml())copyXmlToBinary(*x,d);} 
void YuroExactProcessor::setStateInformation(const void*d,int s){if(auto x=getXmlFromBinary(d,s))if(x->hasTagName(apvts.state.getType()))apvts.replaceState(juce::ValueTree::fromXml(*x));}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new YuroExactProcessor();}

void YuroExactProcessor::armCapture() noexcept {
  if (captureState.load() == 2) return;
  captureState.store(1, std::memory_order_release);
}
void YuroExactProcessor::stopCapture() noexcept {
  const int st=captureState.load();
  if(st==2) captureState.store(3, std::memory_order_release);
  else if(st==1) captureState.store(0, std::memory_order_release);
}
juce::File YuroExactProcessor::writeCapturedWav() {
  if (!captureReady() || capturedFrames <= 0) return {};
  auto out=juce::File::getSpecialLocation(juce::File::tempDirectory)
     .getNonexistentChildFile("808YURO-Capture", ".wav");
  juce::WavAudioFormat format;
  std::unique_ptr<juce::AudioFormatWriter> writer(format.createWriterFor(
      new juce::FileOutputStream(out), sr, 2, 16, {}, 0));
  if(!writer) return {};
  writer->writeFromAudioSampleBuffer(capturedAudio, 0, capturedFrames);
  writer.reset();
  captureState.store(0, std::memory_order_release);
  return out;
}
