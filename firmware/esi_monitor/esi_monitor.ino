#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <LittleFS.h>
#include <PubSubClient.h>
#include <ArduinoOTA.h>
#include <ESP8266mDNS.h>
WiFiClient mqttNet;
PubSubClient mqtt(mqttNet);
String ssid, wifiPass, broker, mqttUser, mqttPass, otaPass, node, model="FA930";
uint16_t mqttPort=1883;
bool fsReady=false, otaReady=false, updating=false;
uint32_t lastConnect=0;
String source="unknown";
String playback[3]={"unknown","unknown","unknown"};
bool stateDirty=true;
const char* sourceNames[]={"TV/AUX","Tuner","Tape","CD","Phono","DCC"};
const uint8_t sourceCodes[]={0,1,2,4,5,7};
const char* deckNames[]={"FC930","CD940","DCC951"};
const uint8_t deckAddr[]={2,4,7};
void observe(const struct Frame& f);
constexpr uint8_t PIN=14;
constexpr uint16_t Q=512, N=64, P=96;
constexpr uint32_t GAP=5000;
ESP8266WebServer server(80);
struct Edge {uint32_t t,d; uint8_t level;};
volatile Edge queue[Q];
volatile uint16_t head=0,tail=0;
volatile uint32_t last=0,lost=0;
volatile uint8_t level=0;
struct Frame {uint32_t id,t,group; uint16_t half; uint8_t n,label; bool truncated; uint16_t p[P];};
Frame frames[N], pending={};
uint16_t pos=0,count=0,half=442;
uint32_t seq=0,group=0,previousEnd=0,seenLost=0;
bool active=false,discard=false;
char labels[32][40]={"Unlabelled"};
uint8_t label=0,labelCount=1;
void IRAM_ATTR edge(){
 uint32_t t=micros(); uint8_t l=digitalRead(PIN);
 uint16_t next=(head+1)%Q;
 if(next!=tail){queue[head].t=t;queue[head].d=t-last;queue[head].level=level;head=next;}else lost++;
 last=t;level=l;
}
void finish(){
 if(!active)return;
 if(pending.n>=4){pending.id=++seq;observe(pending);frames[pos]=pending;pos=(pos+1)%N;if(count<N)count++; }
 active=false;
}
void drain(){
 while(true){
  noInterrupts();
  if(lost!=seenLost){seenLost=lost;tail=head;active=false;discard=true;}
  if(tail==head){bool idle=level==0 && uint32_t(micros()-last)>=GAP;interrupts();if(idle){finish();discard=false;}break;}
  Edge e; e.t=queue[tail].t;e.d=queue[tail].d;e.level=queue[tail].level;tail=(tail+1)%Q;interrupts();
  if(!e.level && e.d>=GAP){finish();discard=false;continue;}
  if(discard)continue;
  if(!active){
   if(!e.level)continue;
   pending=Frame{};pending.t=e.t-e.d;pending.half=half;pending.label=label;
   if(!seq || uint32_t(pending.t-previousEnd)>500000)group++;
   pending.group=group;active=true;
  }
  previousEnd=e.t;
  if(pending.n<P && e.d<32768)pending.p[pending.n++]=uint16_t(e.d)|(e.level?0x8000:0);
  else pending.truncated=true;
 }
}
String escapeJson(const char* s){String r="\"";while(*s){char c=*s++;if(c=='"'||c=='\\')r+='\\';if(uint8_t(c)>=32)r+=c;}return r+"\"";}
String raw(const Frame& f){
 String s;for(int i=0;i<f.n;i++){int d=f.p[i]&32767;int n=(d+f.half/2)/f.half;
 if(n<1||n>4||abs(d-n*f.half)>160){s+="??";continue;}
 while(n--)s+=(f.p[i]&32768)?'1':'0';}return s;
}
String decode(const String& s,int offset){String b;for(unsigned i=offset;i+1<s.length();i+=2){char a=s[i],c=s[i+1];b+=(a=='0'&&c=='1')?'1':(a=='1'&&c=='0')?'0':'?';}return b;}
unsigned errors(const String& s){unsigned n=0;for(unsigned i=0;i<s.length();i++)if(s[i]=='?')n++;return n;}
String hexBits(const String& s){String h;for(unsigned i=0;i+7<s.length();i+=8){String b=s.substring(i,i+8);if(b.indexOf('?')>=0)h+="?? ";else{unsigned v=strtoul(b.c_str(),nullptr,2);if(v<16)h+='0';h+=String(v,HEX)+" ";}}h.toUpperCase();return h;}
String json(const Frame& f){
 String r=raw(f),a=decode(r,0),b=decode(r,1);bool useB=errors(b)<=errors(a);String bits=useB?b:a;
 String hint="";if(bits.startsWith("00100001000001000000000101000001"))hint="CD940 PLAY candidate";
 else if(bits.startsWith("00100001000001000000000101110001"))hint="DCC951 PLAY candidate";
 else if(bits.startsWith("00100001000001000000000100100001"))hint="FC930 PLAY candidate";
 if(useB && r.length()%2==0 && r.endsWith("1") && errors(b)==0)bits+='0';
 if(bits.length()==28 && bits.startsWith("0000000100000001") && errors(bits)==0){
  unsigned addr=strtoul(bits.substring(16,20).c_str(),nullptr,2),cmd=strtoul(bits.substring(20).c_str(),nullptr,2);
  hint=addr==2?"FC930":addr==4?"CD940":addr==7?"DCC951":"Address "+String(addr);
  hint+=" / ";switch(cmd&63){case 53:hint+="PLAY";break;case 54:hint+="STOP";break;case 48:hint+="PAUSE";break;case 32:hint+="NEXT";break;case 33:hint+="PREVIOUS";break;case 50:hint+="REW";break;case 52:hint+="FF";break;case 45:hint+="EJECT";break;default:if((cmd&63)<=9)hint+="Digit "+String(cmd&63);else hint+="Command "+String(cmd&63);}
  hint+=(cmd&128)?" [bit7]":" [no bit7]";
 }
 String j="{\"id\":"+String(f.id)+",\"start_us\":"+String(f.t)+",\"group\":"+String(f.group)+",\"half_us\":"+String(f.half)+",\"label\":"+escapeJson(labels[f.label])+",\"hint\":"+escapeJson(hint.c_str())+",\"truncated\":"+(f.truncated?"true":"false")+",\"offset\":"+String(useB?1:0)+",\"raw\":\""+r+"\",\"bits\":\""+bits+"\",\"hex\":\""+hexBits(bits)+"\",\"a\":\""+a+"\",\"b\":\""+b+"\",\"pulses\":[";
 for(int i=0;i<f.n;i++){if(i)j+=',';j+=String((f.p[i]&32768)?int(f.p[i]&32767):-int(f.p[i]&32767));}return j+"]}";
}
void exportFrames(){
 uint32_t after=server.arg("after").toInt();
 if(server.hasArg("download"))server.sendHeader("Content-Disposition","attachment; filename=esi_capture.json");
 server.setContentLength(CONTENT_LENGTH_UNKNOWN);server.send(200,"application/json","");
 server.sendContent("{\"version\":\"0.6.0\",\"lost_edges\":"+String(seenLost)+",\"total\":"+String(seq)+",\"retained\":"+String(count)+",\"frames\":[");
 bool first=true;uint16_t start=(pos+N-count)%N;
 for(int i=0;i<count;i++){const Frame& f=frames[(start+i)%N];if(f.id<=after)continue;if(!first)server.sendContent(",");first=false;server.sendContent(json(f));yield();}
 server.sendContent("]}");server.sendContent("");
}

constexpr uint8_t TX_PIN=12;
constexpr uint16_t TX_HALF=442;
struct Preset {const char* id;const char* raw;};
const Preset presets[]={
 {"volup_a","11010101010101001100101011010100110101010101010011010101"},
 {"volup_b","11010101010101001100101011010100110101010011010011010101"},
 {"voldown_a","1101010101010100110010101101010011010101010101001101010011"},
 {"voldown_b","1101010101010100110010101101010011010101001101001101010011"},
 {"mute_a","1101010101010100110010101101010011010101010101010010110011"},
 {"mute_b","1101010101010100110010101101010011010101001101010010110011"},
 {"repeat","1010101011"},
 {"standby","110101010101010011010101010101001101010011010010101010101"},
 {"cd","110100110101010011010101010011010101010101010100110011010101010011001101"},
 {"dcc","11010011010101001101010101001101010101010101010011001010110101001100101011"},
 {"tape","110100110101010011010101010011010101010101010100110100110101010011010011"},
 {"src_cd","11001101010101001101010101010101010100101101010011001101"},
 {"src_dcc","110011010101010011010101010101010101001011010100110010101"},
 {"src_aux","11001101010101001101010101010101010100101101010101010101"},
 {"src_tuner","110011010101010011010101010101010101001011010100110101001"},
 {"src_phono","110011010101010011010101010101010101001011010100110011001"},
 {"src_tape","11001101010101001101010101010101010100101101010011010011"}
};
String encodeCommand(uint8_t addr,uint8_t cmd){
 uint32_t word=0x0101000UL|(uint32_t(addr)<<8)|cmd;
 String s="1";s.reserve(57);
 for(int i=27;i>=0;i--)s+=(word&(1UL<<i))?"01":"10";
 while(s.endsWith("0"))s.remove(s.length()-1);
 return s;
}
bool parseByte(const String& s,int max,int& out){
 if(!s.length()||s.length()>3)return false;
 out=0;for(unsigned i=0;i<s.length();i++){if(s[i]<'0'||s[i]>'9')return false;out=out*10+s[i]-'0';}
 return out<=max;
}
bool ampVariant=false;
String ampRaw(const String& id){for(const auto& p:presets)if(String(p.id)==id+(ampVariant?"_b":"_a"))return p.raw;return "";}
bool emit(const String& s){
 if(updating)return false;
 drain();if(digitalRead(PIN)||uint32_t(micros()-last)<GAP)return false;
 uint32_t deadline=micros();bool ok=true;
 for(unsigned i=0;i<s.length();i++){bool high=s[i]=='1';digitalWrite(TX_PIN,high?HIGH:LOW);deadline+=TX_HALF;while(int32_t(micros()-deadline)<0){if(!high && int32_t(deadline-micros())<int32_t(TX_HALF-100)&&digitalRead(PIN)){ok=false;break;}}if(!ok||int32_t(micros()-deadline)>80){ok=false;break;}}
 digitalWrite(TX_PIN,LOW);drain();return ok;
}
void transmit(){
 String s=server.arg("raw");
 if(server.hasArg("addr")||server.hasArg("cmd")){
  int a,b;if(!parseByte(server.arg("addr"),15,a)||!parseByte(server.arg("cmd"),255,b)){server.send(400,"text/plain","Invalid address or command");return;}
  s=encodeCommand(a,b);
 }
 String ampId=server.arg("amp");
 if(ampId=="volup"||ampId=="voldown"||ampId=="mute")s=ampRaw(ampId);
 if(server.hasArg("preset")){s="";for(const auto& p:presets)if(server.arg("preset")==p.id){s=p.raw;break;}}
 if(s.length()<4||s.length()>96||s[0]!='1'||s[s.length()-1]!='1'){server.send(400,"text/plain","Raw must start/end HIGH, 4-96 half bits");return;}
 for(unsigned i=0;i<s.length();i++)if(s[i]!='0'&&s[i]!='1'){server.send(400,"text/plain","Only 0 and 1 allowed");return;}
 bool ok=emit(s);if(ok&&ampId.length())ampVariant=!ampVariant;
 server.send(ok?200:409,"text/plain",ok?"Frame emitted; verify device response":"TX busy, updating or timing overrun");
}


String base(){return "philips_esi/"+node;}
String presetRaw(const String& id){for(const auto& p:presets)if(id==p.id)return p.raw;return "";}
void observe(const Frame& f){
 if(f.truncated)return;
 String r=raw(f),b=decode(r,1);
 if(r.length()%2==0 && r.endsWith("1") && errors(b)==0)b+='0';
 if(errors(b))return;
 if(b.length()==28 && (b.startsWith("01000001000000000011")||b.startsWith("01000001000000001000"))){
  unsigned v=strtoul(b.substring(24).c_str(),nullptr,2);
  for(int i=0;i<6;i++)if(v==sourceCodes[i]){source=sourceNames[i];stateDirty=true;}
 }
 if(b.length()==36 && b.startsWith("001000010000010000000001")){
  unsigned a=strtoul(b.substring(24,28).c_str(),nullptr,2);
  for(int i=0;i<3;i++)if(a==deckAddr[i]){playback[i]="play event";stateDirty=true;}
 }
}
void loadConfig(){
 fsReady=LittleFS.begin();if(!fsReady)return;
 File f=LittleFS.open("/config","r");if(!f)return;
 String* fields[]={&ssid,&wifiPass,&broker,&mqttUser,&mqttPass,&otaPass,&model};
 for(auto p:fields){*p=f.readStringUntil('\n');p->trim();}
 int port=f.readStringUntil('\n').toInt();if(port>0&&port<=65535)mqttPort=port;
 if(model!="FR931")model="FA930";
}
bool saveConfig(){
 if(!fsReady)return false;File f=LittleFS.open("/config.tmp","w");if(!f)return false;
 String* fields[]={&ssid,&wifiPass,&broker,&mqttUser,&mqttPass,&otaPass,&model};
 for(auto p:fields)f.println(*p);f.println(mqttPort);f.close();
 return LittleFS.rename("/config.tmp","/config");
}
void publishState(){
 if(!mqtt.connected())return;
 bool ok=mqtt.publish((base()+"/source").c_str(),source.c_str(),true);
 for(int i=0;i<3;i++)ok=mqtt.publish((base()+"/"+deckNames[i]+"/event").c_str(),playback[i].c_str(),true)&&ok;
 stateDirty=!ok;
}
void discovery(const String& kind,const String& id,const String& name,const String& fields){
 String j="{\"name\":"+escapeJson(name.c_str())+",\"unique_id\":\""+node+"_"+id+"\",\"availability_topic\":\""+base()+"/availability\",\"device\":{\"identifiers\":[\""+node+"\"],\"name\":\"Philips ESI "+model+"\",\"manufacturer\":\"Philips / DIY\"},"+fields+"}";
 mqtt.publish(("homeassistant/"+kind+"/"+node+"/"+id+"/config").c_str(),j.c_str(),true);drain();yield();
}
void buttonDiscovery(const String& id,const String& name,const String& payload){
 discovery("button",id,name,"\"command_topic\":\""+base()+"/command\",\"payload_press\":"+escapeJson(payload.c_str()));
}
void discover(){
 discovery("select","source","Source","\"command_topic\":\""+base()+"/source/set\",\"state_topic\":\""+base()+"/source\",\"options\":[\"CD\",\"DCC\",\"Tape\",\"Tuner\",\"Phono\",\"TV/AUX\"]");
 buttonDiscovery("volup","Volume up","volup_a");buttonDiscovery("voldown","Volume down","voldown_a");buttonDiscovery("mute","Mute toggle","mute_a");buttonDiscovery("standby","Standby (experimental)","standby");
 const uint8_t cmds[]={53,54,48,32,33,50,52};const char* names[]={"Play","Stop","Pause","Next","Previous","Rewind","Fast forward"};
 for(int i=0;i<3;i++){
  for(int k=0;k<7;k++)buttonDiscovery(String(deckNames[i])+"_"+cmds[k],String(deckNames[i])+" "+names[k],String(deckAddr[i])+":"+String(cmds[k]));
  discovery("sensor",String(deckNames[i])+"_event",String(deckNames[i])+" last observed event","\"state_topic\":\""+base()+"/"+deckNames[i]+"/event\"");
 }
}
String queued, queuedAmp, queuedSource;
uint32_t queuedAt=0, holdUntil=0, nextVolume=0;
String holdAmp;
void onMqtt(char* topic,byte* payload,unsigned int len){
 if(len>40||updating)return;String s;for(unsigned i=0;i<len;i++)s+=char(payload[i]);s.trim();String r,amp,src;
 if(String(topic)==base()+"/source/set"){
  const char* ids[]={"src_aux","src_tuner","src_tape","src_cd","src_phono","src_dcc"};
  for(int i=0;i<6;i++)if(s==sourceNames[i]){r=presetRaw(ids[i]);src=s;}
 }else if(String(topic)==base()+"/command"){
  if(s=="hold_stop"){holdAmp="";return;}
  if(s=="hold_up"||s=="hold_down"){holdAmp=s=="hold_up"?"volup":"voldown";holdUntil=millis()+900;return;}
  int p=s.indexOf(':');int a,b;
  if(p>0&&parseByte(s.substring(0,p),15,a)&&parseByte(s.substring(p+1),63,b))r=encodeCommand(a,b|128);
  else if(s=="volup_a"||s=="voldown_a"||s=="mute_a"){amp=s.substring(0,s.length()-2);r=ampRaw(amp);}
  else if(s=="standby")r=presetRaw(s);
 }
 if(r.length()){
  if(queued.length()){mqtt.publish((base()+"/result").c_str(),"queue busy",false);return;}
  queued=r;queuedAmp=amp;queuedSource=src;queuedAt=millis();
 }else mqtt.publish((base()+"/result").c_str(),"invalid command",false);
}
void serviceTx(){
 if(updating||!mqtt.connected()){queued="";holdAmp="";return;}
 if(queued.length()){
  if(millis()-queuedAt>600){queued="";mqtt.publish((base()+"/result").c_str(),"bus busy timeout",false);return;}
  if(digitalRead(PIN)||uint32_t(micros()-last)<GAP)return;
  bool ok=emit(queuedAmp.length()?ampRaw(queuedAmp):queued);
  if(ok&&queuedAmp.length())ampVariant=!ampVariant;
  if(ok&&queuedSource.length()){source=queuedSource;stateDirty=true;}
  queued="";mqtt.publish((base()+"/result").c_str(),ok?"emitted":"aborted",false);return;
 }
 if(holdAmp.length()){
  if(int32_t(millis()-holdUntil)>=0){holdAmp="";return;}
  if(int32_t(millis()-nextVolume)>=0&&!digitalRead(PIN)&&uint32_t(micros()-last)>=GAP){
   if(emit(ampRaw(holdAmp)))ampVariant=!ampVariant;
   nextVolume=millis()+180;
  }
 }
}
void networkLoop(){
 if(otaReady)ArduinoOTA.handle();
 if(updating||WiFi.status()!=WL_CONNECTED||!broker.length())return;
 if(!mqtt.connected()){
  if(uint32_t(millis()-lastConnect)<10000)return;lastConnect=millis();
  if(mqtt.connect(node.c_str(),mqttUser.c_str(),mqttPass.c_str(),(base()+"/availability").c_str(),0,true,"offline")){
   mqtt.publish((base()+"/availability").c_str(),"online",true);
   mqtt.subscribe((base()+"/command").c_str());mqtt.subscribe((base()+"/source/set").c_str());discover();stateDirty=true;
  }
 }else{mqtt.loop();serviceTx();if(stateDirty)publishState();}
}
void apiRoutes(){
 server.on("/api/info",HTTP_GET,[]{
  server.send(200,"application/json","{\"version\":\"0.6.0\",\"node\":"+escapeJson(node.c_str())+",\"model\":"+escapeJson(model.c_str())+",\"source\":"+escapeJson(source.c_str())+",\"lost_edges\":"+String(seenLost)+",\"heap\":"+String(ESP.getFreeHeap())+"}");
 });
 server.on("/api/command",HTTP_POST,[]{
  String action=server.arg("action"),r,src;
  bool amp=action=="volup"||action=="voldown"||action=="mute";
  if(amp)r=ampRaw(action);
  else if(action=="standby")r=presetRaw(action);
  else if(action=="source"){
   const char* ids[]={"src_aux","src_tuner","src_tape","src_cd","src_phono","src_dcc"};
   for(int i=0;i<6;i++)if(server.arg("value")==sourceNames[i]){r=presetRaw(ids[i]);src=sourceNames[i];}
  }else if(action=="transport"){
   int a,b;if(parseByte(server.arg("addr"),15,a)&&parseByte(server.arg("cmd"),63,b)&&(a==2||a==4||a==7))r=encodeCommand(a,b|128);
  }
  if(!r.length()){server.send(400,"text/plain","Invalid command");return;}
  if(!emit(r)){server.send(409,"text/plain","Bus busy or aborted");return;}
  if(amp)ampVariant=!ampVariant;
  if(src.length()){source=src;stateDirty=true;}
  server.send(200,"text/plain","emitted");
 });
}
void configRoutes(){
 server.on("/settings",HTTP_GET,[]{
  String j="{\"ssid\":"+escapeJson(ssid.c_str())+",\"broker\":"+escapeJson(broker.c_str())+",\"user\":"+escapeJson(mqttUser.c_str())+",\"port\":"+String(mqttPort)+",\"model\":"+escapeJson(model.c_str())+",\"node\":"+escapeJson(node.c_str())+",\"ip\":"+escapeJson(WiFi.localIP().toString().c_str())+"}";
  server.send(200,"application/json",j);
 });
 server.on("/settings",HTTP_POST,[]{
  if(!fsReady){server.send(503,"text/plain","LittleFS unavailable");return;}
  const char* keys[]={"ssid","wifiPass","broker","user","mqttPass","otaPass","model"};
  for(auto k:keys){String v=server.arg(k);if(v.length()>64||v.indexOf('\n')>=0||v.indexOf('\r')>=0){server.send(400,"text/plain","Invalid field");return;}}
  int port=server.arg("port").toInt();if(port<1||port>65535){server.send(400,"text/plain","Invalid port");return;}
  ssid=server.arg("ssid");broker=server.arg("broker");mqttUser=server.arg("user");model=server.arg("model")=="FR931"?"FR931":"FA930";mqttPort=port;
  if(server.arg("wifiPass").length())wifiPass=server.arg("wifiPass");
  if(server.arg("mqttPass").length())mqttPass=server.arg("mqttPass");
  if(server.arg("otaPass").length())otaPass=server.arg("otaPass");
  if(!saveConfig()){server.send(500,"text/plain","Save failed");return;}
  server.send(200,"text/plain","Saved; restarting");delay(250);ESP.restart();
 });
}

const char page[] PROGMEM=R"HTML(
<!doctype html><meta name="viewport" content="width=device-width,initial-scale=1"><title>Philips ESI Monitor</title>
<style>body{font:15px system-ui;background:#111820;color:#e5edf5;margin:16px}button,input{padding:9px;margin:4px;background:#253747;color:white;border:1px solid #53677a;border-radius:5px}article{background:#1b2632;padding:12px;margin:8px 0;border-radius:8px}pre{white-space:pre-wrap;overflow-wrap:anywhere;color:#8ce5b0}svg{width:100%;height:65px}small{color:#aab8c6}button,select{cursor:pointer}body{max-width:760px;margin:16px auto;padding:0 12px}.keys,.digits{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:4px;margin-top:8px}.keys button,.digits button{min-height:44px;touch-action:manipulation}.digits{max-width:360px}nav{display:flex;flex-wrap:wrap}#txstatus{min-height:1.5em;color:#8ce5b0}input[type=number]{width:65px}select{max-width:100%;padding:8px}#rawtx{width:85%}</style>
<h1>Philips 900 Series <small>v0.6.0</small></h1><nav><button onclick="tab('remote')">Remote</button><button onclick="tab('monitor')">Monitor</button><button onclick="tab('builder')">Command builder</button></nav><p id="txstatus" role="status"></p><button onclick="tab('settings');loadSettings()">Settings</button><section id="settings" hidden><article><b>Network and Home Assistant</b><p>Trusted LAN only. Blank password fields preserve existing passwords. Save restarts the ESP.</p><div id="netinfo"></div><form id="netform"><p>WiFi SSID<br><input name="ssid" type="text" maxlength="64"></p><p>WiFi password<br><input name="wifiPass" type="password" maxlength="64"></p><p>MQTT broker IP/host<br><input name="broker" type="text" maxlength="64"></p><p>MQTT port<br><input name="port" type="text" maxlength="64"></p><p>MQTT user<br><input name="user" type="text" maxlength="64"></p><p>MQTT password<br><input name="mqttPass" type="password" maxlength="64"></p><p>OTA password (required to enable)<br><input name="otaPass" type="password" maxlength="64"></p><p>Amplifier <select name="model"><option>FA930</option><option>FR931</option></select></p><button type="submit">Save and restart</button></form></article></section><section id="remote"><article><b>FA930 amplifier</b><div class="keys"><button onclick="sendTx({preset:'src_cd'})">CD</button><button onclick="sendTx({preset:'src_dcc'})">DCC</button><button onclick="sendTx({preset:'src_tape'})">Tape</button><button onclick="sendTx({preset:'src_tuner'})">Tuner</button><button onclick="sendTx({preset:'src_phono'})">Phono</button><button onclick="sendTx({preset:'src_aux'})">TV/AUX</button></div><div class="keys"><button id="vd">Volume −</button><button onclick="amp('mute')">Mute</button><button id="vu">Volume +</button><button onclick="sendTx({preset:'standby'})">Standby*</button></div></article><article><b>CD940</b><div class="keys"><button onclick="command(4,33)">Previous</button><button onclick="command(4,53)">Play</button><button onclick="command(4,48)">Pause</button><button onclick="command(4,54)">Stop</button><button onclick="command(4,32)">Next</button><button onclick="command(4,50)">REW</button><button onclick="command(4,52)">FF</button><button onclick="command(4,45)">Eject</button></div><div class="digits"><button onclick="command(4,1)">1</button><button onclick="command(4,2)">2</button><button onclick="command(4,3)">3</button><button onclick="command(4,4)">4</button><button onclick="command(4,5)">5</button><button onclick="command(4,6)">6</button><button onclick="command(4,7)">7</button><button onclick="command(4,8)">8</button><button onclick="command(4,9)">9</button><button onclick="command(4,0)">0</button></div></article><article><b>DCC951</b><div class="keys"><button onclick="command(7,33)">Previous</button><button onclick="command(7,53)">Play</button><button onclick="command(7,48)">Pause</button><button onclick="command(7,54)">Stop</button><button onclick="command(7,32)">Next</button><button onclick="command(7,50)">REW</button><button onclick="command(7,52)">FF</button></div><div class="digits"><button onclick="command(7,1)">1</button><button onclick="command(7,2)">2</button><button onclick="command(7,3)">3</button><button onclick="command(7,4)">4</button><button onclick="command(7,5)">5</button><button onclick="command(7,6)">6</button><button onclick="command(7,7)">7</button><button onclick="command(7,8)">8</button><button onclick="command(7,9)">9</button><button onclick="command(7,0)">0</button></div></article><article><b>FC930</b><div class="keys"><button onclick="command(2,33)">Previous</button><button onclick="command(2,53)">Play</button><button onclick="command(2,48)">Pause</button><button onclick="command(2,54)">Stop</button><button onclick="command(2,32)">Next</button><button onclick="command(2,50)">REW</button><button onclick="command(2,52)">FF</button></div><small>Next / Previous search for silence on tape.</small></article><small>* Standby and some device/command combinations remain experimental.</small></section><section id="builder" hidden><article><b>Dynamic ESI command</b><p>Address <input id="addr" type="number" min="0" max="15" value="2"> RC5 <input id="cmd" type="number" min="0" max="63" value="53"></p><label><input id="flag7" type="checkbox" checked> Bit 7</label><label><input id="flag6" type="checkbox"> Bit 6</label><button onclick="build(true)">Send command</button><pre id="preview"></pre></article>
<article><b>Experimental transmitter — GPIO12 / D6</b><p>Test with scope and dummy load first. Each Send click transmits one frame immediately. Source notifications are not verified control commands. A/B are observed toggle variants.</p><select id="preset"><option value="volup_a">Volume + A</option><option value="volup_b">Volume + B</option><option value="voldown_a">Volume - A</option><option value="voldown_b">Volume - B</option><option value="mute_a">Mute toggle A</option><option value="mute_b">Mute toggle B</option><option value="repeat">Repeat (experimental)</option><option value="standby">Standby</option><option value="cd">CD PLAY event</option><option value="dcc">DCC PLAY event</option><option value="tape">Tape PLAY event</option><option value="src_cd">CD source notification A</option><option value="src_dcc">DCC source notification A</option><option value="src_aux">TV/AUX source notification A</option><option value="src_tuner">Tuner source notification A</option><option value="src_phono">Phono source notification A</option><option value="src_tape">Tape source notification A</option></select><button onclick="sendTx({preset:document.querySelector('#preset').value})">Send preset</button><p><input id="rawtx" maxlength="96" placeholder="Raw half-bit string"><button onclick="sendTx({raw:document.querySelector('#rawtx').value})">Send raw</button></p></article></section><section id="monitor" hidden><p id="status">Connecting...</p><input id="label" maxlength="39" placeholder="Measurement label"><button onclick="setLabel()">Set label</button>
<input id="half" type="number" value="442" min="300" max="600"><button onclick="timing()">Set half-bit (us)</button>
<button onclick="paused=!paused;this.textContent=paused?'Resume':'Pause'">Pause</button>
<button onclick="location.href='/frames?download=1'">Download JSON</button><button onclick="clearAll()">Clear</button><main id="list"></main></section>
<script>
let last=0,paused=false,busy=false;
let txBusy=false,variant=false,hold=null,activeTab='remote';
function tab(id){stopHold();activeTab=id;for(let s of ['remote','monitor','builder','settings'])document.getElementById(s).hidden=s!==id;if(id==='monitor')poll();}
async function sendTx(data){if(txBusy||busy)return false;txBusy=true;try{let r=await fetch('/tx',{method:'POST',body:new URLSearchParams(data)});document.querySelector('#txstatus').textContent=await r.text();return r.ok;}catch(e){document.querySelector('#txstatus').textContent='TX connection error';return false;}finally{txBusy=false;}}
function command(addr,cmd){return sendTx({addr,cmd:cmd|128});}
async function amp(id){return await sendTx({amp:id});}
function stopHold(){if(hold){hold.cancelled=true;clearTimeout(hold.timer);hold=null;}}
function startHold(id,e){e.preventDefault();stopHold();e.currentTarget.setPointerCapture(e.pointerId);let h={cancelled:false,timer:null};hold=h;async function tick(){if(h.cancelled)return;let ok=await amp(id);if(!h.cancelled&&ok)h.timer=setTimeout(tick,180);else if(hold===h)stopHold();}tick();}
for(let [el,id] of [['vd','voldown'],['vu','volup']]){let b=document.getElementById(el);b.addEventListener('pointerdown',e=>startHold(id,e));for(let ev of ['pointerup','pointercancel','lostpointercapture'])b.addEventListener(ev,stopHold);b.addEventListener('click',e=>{if(e.detail===0)amp(id);});}
window.addEventListener('blur',stopHold);document.addEventListener('visibilitychange',()=>{if(document.hidden)stopHold();});
function build(send=false){let a=Number(document.getElementById('addr').value),n=Number(document.getElementById('cmd').value);if(!Number.isInteger(a)||a<0||a>15||!Number.isInteger(n)||n<0||n>63)return;let b=n|(document.getElementById('flag7').checked?128:0)|(document.getElementById('flag6').checked?64:0);let hex='0101'+a.toString(16)+b.toString(16).padStart(2,'0');let raw=('1'+[...hex].map(x=>parseInt(x,16).toString(2).padStart(4,'0')).join('').split('').map(x=>x==='1'?'01':'10').join('')).replace(/0+$/,'');document.getElementById('preview').textContent=hex.toUpperCase()+'\\n'+raw;if(send)sendTx({addr:a,cmd:b});}
for(let id of ['addr','cmd','flag7','flag6'])document.getElementById(id).addEventListener('input',()=>build());build();
async function post(path,data){let r=await fetch(path,{method:'POST',body:new URLSearchParams(data)});if(!r.ok)alert(await r.text());}
async function setLabel(){await post('/label',{value:document.querySelector('#label').value});}
async function timing(){await post('/timing',{value:document.querySelector('#half').value});}
async function clearAll(){if(!confirm('Clear capture?'))return;await post('/clear',{});last=0;document.querySelector('#list').replaceChildren();}
function render(f){let a=document.createElement('article'),h=document.createElement('b');h.textContent='#'+f.id+' | Group '+f.group+' | '+f.label+' | '+f.hint;a.append(h);let p=document.createElement('pre');p.textContent=f.hex+'\nBits: '+f.bits+'\nOffset: '+f.offset+(f.truncated?' TRUNCATED':'');a.append(p);
let svg=document.createElementNS('http://www.w3.org/2000/svg','svg'),path=document.createElementNS(svg.namespaceURI,'path'),x=0,d='M0 50';for(let v of f.pulses){let y=v>0?8:50;d+=' V'+y+' H'+(x+=Math.abs(v));}svg.setAttribute('viewBox','0 0 '+Math.max(x,1)+' 60');svg.setAttribute('preserveAspectRatio','none');path.setAttribute('d',d);path.setAttribute('stroke','#8ce5b0');path.setAttribute('stroke-width','1.5');path.setAttribute('vector-effect','non-scaling-stroke');path.setAttribute('fill','none');svg.append(path);a.append(svg);document.querySelector('#list').prepend(a);while(document.querySelector('#list').children.length>64)document.querySelector('#list').lastChild.remove();}
async function poll(){if(paused||busy||txBusy||activeTab!=='monitor')return;busy=true;try{let r=await fetch('/frames?after='+last,{cache:'no-store'}),j=await r.json();if(j.total<last){last=0;document.querySelector('#list').replaceChildren();}for(let f of j.frames){render(f);last=f.id;}document.querySelector('#status').textContent='Captured '+j.total+' | Retained '+j.retained+' / 64 | Lost edges '+j.lost_edges;}catch(e){document.querySelector('#status').textContent='Connection interrupted';}finally{busy=false;}}
async function loadSettings(){let j=await (await fetch('/settings')).json();for(let k of ['ssid','broker','port','user','model'])document.getElementById('netform').elements[k].value=j[k];document.getElementById('netinfo').textContent=j.node+' | LAN IP '+j.ip;}
document.getElementById('netform').onsubmit=async e=>{e.preventDefault();let r=await fetch('/settings',{method:'POST',body:new URLSearchParams(new FormData(e.target))});document.getElementById('txstatus').textContent=await r.text();};
setInterval(poll,1200);poll();
</script>)HTML";
void setup(){
 digitalWrite(TX_PIN,LOW);pinMode(TX_PIN,OUTPUT);Serial.begin(115200);pinMode(PIN,INPUT);loadConfig();node="esi-"+String(ESP.getChipId(),HEX);
 WiFi.persistent(false);WiFi.mode(WIFI_AP_STA);WiFi.hostname(node);WiFi.softAP(("Philips-ESI-"+String(ESP.getChipId(),HEX)).c_str(),"philips900");
 if(ssid.length())WiFi.begin(ssid.c_str(),wifiPass.c_str());
 mqtt.setServer(broker.c_str(),mqttPort);mqtt.setCallback(onMqtt);mqtt.setBufferSize(1024);mqtt.setSocketTimeout(1);mqttNet.setTimeout(1000);
 if(otaPass.length()){ArduinoOTA.setHostname(node.c_str());ArduinoOTA.setPassword(otaPass.c_str());ArduinoOTA.onStart([](){updating=true;digitalWrite(TX_PIN,LOW);if(mqtt.connected()){mqtt.publish((base()+"/availability").c_str(),"offline",true);mqtt.disconnect();}});ArduinoOTA.onError([](ota_error_t){updating=false;});ArduinoOTA.begin();otaReady=true;}
 configRoutes();apiRoutes();
 server.on("/",[]{server.send_P(200,"text/html",page);});
 server.on("/frames",exportFrames);
 server.on("/tx",HTTP_POST,transmit);
 server.on("/label",HTTP_POST,[]{String s=server.arg("value");if(!s.length()||s.length()>39){server.send(400,"text/plain","Label must be 1-39 bytes");return;}for(int i=0;i<labelCount;i++)if(s==labels[i]){label=i;server.send(200,"text/plain","OK");return;}if(labelCount>=32){server.send(400,"text/plain","Label limit reached; clear capture first");return;}label=labelCount++;s.toCharArray(labels[label],40);server.send(200,"text/plain","OK");});
 server.on("/timing",HTTP_POST,[]{int v=server.arg("value").toInt();if(v<300||v>600){server.send(400,"text/plain","Range 300-600 us");return;}half=v;server.send(200,"text/plain","OK");});
 server.on("/clear",HTTP_POST,[]{noInterrupts();tail=head;interrupts();active=false;discard=true;count=pos=0;label=0;labelCount=1;server.send(200,"text/plain","OK");});
 server.begin();last=micros();level=digitalRead(PIN);attachInterrupt(digitalPinToInterrupt(PIN),edge,CHANGE);
 Serial.println(WiFi.softAPIP());
}
bool mdnsReady=false;
void loop(){drain();server.handleClient();drain();networkLoop();
 if(WiFi.status()==WL_CONNECTED&&!mdnsReady){
  mdnsReady=otaReady||MDNS.begin(node.c_str());
  if(mdnsReady){MDNS.addService("philips-esi","tcp",80);MDNS.addServiceTxt("philips-esi","tcp","node",node.c_str());}
 }
 if(mdnsReady&&!otaReady)MDNS.update();
 drain();yield();}
