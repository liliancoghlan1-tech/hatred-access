// Independent of cursor placement. Only the game's traced capsule can start this cue.
struct AimPulse {
 bool playing=false;
 unsigned starts=0;
 bool update(Sound& sound,bool on,float volume=.56f){
 if(on==playing)return true;
 if(!on){
 auto voice=sound.voices[4];
 if(voice){voice->Stop();voice->FlushSourceBuffers();}
 playing=false;return true;
 }
 if(!sound.init())return false;
 // A short, damped wood impact and silence form a 300 ms loop at 24 kHz.
 static const vector<short> tap=[]{
 vector<short> pcm(7200);
 for(int i=0;i<2880&&i<int(sizeof(clip3)/sizeof(short));i++){
 float envelope=i<1440?1.f:(2880-i)/1440.f;
 pcm[i]=short(clip3[i]*envelope);
 }
 return pcm;
 }();
 auto voice=sound.voices[4];
 float gains[]={volume*.70710678f,volume*.70710678f};
 XAUDIO2_BUFFER buf={};buf.pAudioData=(const BYTE*)tap.data();
 buf.AudioBytes=UINT32(tap.size()*sizeof(short));buf.LoopCount=XAUDIO2_LOOP_INFINITE;
 if(FAILED(voice->SetOutputMatrix(sound.master,1,2,gains))||
 FAILED(voice->SubmitSourceBuffer(&buf))||FAILED(voice->Start())){
 voice->Stop();voice->FlushSourceBuffers();return false;
 }
 starts++;playing=true;return true;
 }
};
bool tracedPerson(P me,P capsule){
 if(!capsule)return false;
 P actor=ptr(capsule+168);
 if(!actor)actor=ptr(capsule+32);
 return actor&&actor!=me&&ptr(actor+1336)==capsule&&alive(actor)&&isa(actor,L"HatredBaseCharacter");
}
