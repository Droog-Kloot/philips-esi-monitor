#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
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
 if(pending.n>=4){pending.id=++seq;frames[pos]=pending;pos=(pos+1)%N;if(count<N)count++; }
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
 String j="{\"id\":"+String(f.id)+",\"start_us\":"+String(f.t)+",\"group\":"+String(f.group)+",\"half_us\":"+String(f.half)+",\"label\":"+escapeJson(labels[f.label])+",\"hint\":"+escapeJson(hint.c_str())+",\"truncated\":"+(f.truncated?"true":"false")+",\"offset\":"+String(useB?1:0)+",\"raw\":\""+r+"\",\"bits\":\""+bits+"\",\"hex\":\""+hexBits(bits)+"\",\"a\":\""+a+"\",\"b\":\""+b+"\",\"pulses\":[";
 for(int i=0;i<f.n;i++){if(i)j+=',';j+=String((f.p[i]&32768)?int(f.p[i]&32767):-int(f.p[i]&32767));}return j+"]}";
}
void exportFrames(){
 uint32_t after=server.arg("after").toInt();
 if(server.hasArg("download"))server.sendHeader("Content-Disposition","attachment; filename=esi_capture.json");
 server.setContentLength(CONTENT_LENGTH_UNKNOWN);server.send(200,"application/json","");
 server.sendContent("{\"version\":\"0.3.0\",\"lost_edges\":"+String(seenLost)+",\"total\":"+String(seq)+",\"retained\":"+String(count)+",\"frames\":[");
 bool first=true;uint16_t start=(pos+N-count)%N;
 for(int i=0;i<count;i++){const Frame& f=frames[(start+i)%N];if(f.id<=after)continue;if(!first)server.sendContent(",");first=false;server.sendContent(json(f));yield();}
 server.sendContent("]}");server.sendContent("");
}

constexpr uint8_t TX_PIN=12;
constexpr uint16_t TX_HALF=442;
bool armed=false;
uint32_t armedAt=0;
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
bool txArmed(){return armed && uint32_t(millis()-armedAt)<60000;}
void transmit(){
 if(!txArmed()){server.send(403,"text/plain","TX not armed");return;}
 String s=server.arg("raw");
 if(server.hasArg("preset")){s="";for(const auto& p:presets)if(server.arg("preset")==p.id){s=p.raw;break;}}
 if(s.length()<4||s.length()>96||s[0]!='1'||s[s.length()-1]!='1'){server.send(400,"text/plain","Raw must start/end HIGH, 4-96 half bits");return;}
 for(unsigned i=0;i<s.length();i++)if(s[i]!='0'&&s[i]!='1'){server.send(400,"text/plain","Only 0 and 1 allowed");return;}
 drain();
 if(digitalRead(PIN)||uint32_t(micros()-last)<GAP){server.send(409,"text/plain","Bus busy");return;}
 // One shot only. Keep interrupts enabled for RX and WiFi; abort on timing overrun.
 armed=false;
 uint32_t deadline=micros();bool ok=true;
 for(unsigned i=0;i<s.length();i++){
  bool high=s[i]=='1';digitalWrite(TX_PIN,high?HIGH:LOW);
  deadline+=TX_HALF;
  while(int32_t(micros()-deadline)<0){
   if(!high && int32_t(deadline-micros())<int32_t(TX_HALF-100) && digitalRead(PIN)){ok=false;break;}
  }
  if(!ok||int32_t(micros()-deadline)>80){ok=false;break;}
 }
 digitalWrite(TX_PIN,LOW);
 drain();
 server.send(ok?200:409,"text/plain",ok?"Frame emitted; verify RX and device response":"TX aborted: bus activity or timing overrun");
}

const char page[] PROGMEM=R"HTML(
<!doctype html><meta name="viewport" content="width=device-width,initial-scale=1"><title>Philips ESI Monitor</title>
<style>body{font:15px system-ui;background:#111820;color:#e5edf5;margin:16px}button,input{padding:9px;margin:4px;background:#253747;color:white;border:1px solid #53677a;border-radius:5px}article{background:#1b2632;padding:12px;margin:8px 0;border-radius:8px}pre{white-space:pre-wrap;overflow-wrap:anywhere;color:#8ce5b0}svg{width:100%;height:65px}small{color:#aab8c6}</style>
<h1>Philips ESI Monitor v0.3.0</h1><p id="status">Connecting...</p>
<article><b>Experimental transmitter — GPIO12 / D6</b><p>Test with scope and dummy load first. One frame per arm; expires after 60 seconds. Source notifications are not verified control commands. A/B are observed toggle variants.</p><button onclick="armTx()">Arm one transmission</button><button onclick="post('/disarm',{})">Disarm</button><select id="preset"><option value="volup_a">Volume + A</option><option value="volup_b">Volume + B</option><option value="voldown_a">Volume - A</option><option value="voldown_b">Volume - B</option><option value="mute_a">Mute toggle A</option><option value="mute_b">Mute toggle B</option><option value="repeat">Repeat (experimental)</option><option value="standby">Standby</option><option value="cd">CD PLAY event</option><option value="dcc">DCC PLAY event</option><option value="tape">Tape PLAY event</option><option value="src_cd">CD source notification A</option><option value="src_dcc">DCC source notification A</option><option value="src_aux">TV/AUX source notification A</option><option value="src_tuner">Tuner source notification A</option><option value="src_phono">Phono source notification A</option><option value="src_tape">Tape source notification A</option></select><button onclick="sendTx({preset:document.querySelector('#preset').value})">Send preset</button><p><input id="rawtx" maxlength="96" placeholder="Raw half-bit string"><button onclick="sendTx({raw:document.querySelector('#rawtx').value})">Send raw</button></p><p id="txstatus"></p></article><input id="label" maxlength="39" placeholder="Measurement label"><button onclick="setLabel()">Set label</button>
<input id="half" type="number" value="442" min="300" max="600"><button onclick="timing()">Set half-bit (us)</button>
<button onclick="paused=!paused;this.textContent=paused?'Resume':'Pause'">Pause</button>
<button onclick="location.href='/frames?download=1'">Download JSON</button><button onclick="clearAll()">Clear</button><main id="list"></main>
<script>
let last=0,paused=false,busy=false;
async function armTx(){if(confirm('Arm experimental TX? Verify wiring and set amplifier volume low.')){let r=await fetch('/arm',{method:'POST'});document.querySelector('#txstatus').textContent=await r.text();}}
async function sendTx(data){let r=await fetch('/tx',{method:'POST',body:new URLSearchParams(data)});document.querySelector('#txstatus').textContent=await r.text();}
async function post(path,data){let r=await fetch(path,{method:'POST',body:new URLSearchParams(data)});if(!r.ok)alert(await r.text());}
async function setLabel(){await post('/label',{value:document.querySelector('#label').value});}
async function timing(){await post('/timing',{value:document.querySelector('#half').value});}
async function clearAll(){if(!confirm('Clear capture?'))return;await post('/clear',{});last=0;document.querySelector('#list').replaceChildren();}
function render(f){let a=document.createElement('article'),h=document.createElement('b');h.textContent='#'+f.id+' | Group '+f.group+' | '+f.label+' | '+f.hint;a.append(h);let p=document.createElement('pre');p.textContent=f.hex+'\nBits: '+f.bits+'\nOffset: '+f.offset+(f.truncated?' TRUNCATED':'');a.append(p);
let svg=document.createElementNS('http://www.w3.org/2000/svg','svg'),path=document.createElementNS(svg.namespaceURI,'path'),x=0,d='M0 50';for(let v of f.pulses){let y=v>0?8:50;d+=' V'+y+' H'+(x+=Math.abs(v));}svg.setAttribute('viewBox','0 0 '+Math.max(x,1)+' 60');svg.setAttribute('preserveAspectRatio','none');path.setAttribute('d',d);path.setAttribute('stroke','#8ce5b0');path.setAttribute('stroke-width','1.5');path.setAttribute('vector-effect','non-scaling-stroke');path.setAttribute('fill','none');svg.append(path);a.append(svg);document.querySelector('#list').prepend(a);while(document.querySelector('#list').children.length>64)document.querySelector('#list').lastChild.remove();}
async function poll(){if(paused||busy)return;busy=true;try{let r=await fetch('/frames?after='+last,{cache:'no-store'}),j=await r.json();if(j.total<last){last=0;document.querySelector('#list').replaceChildren();}for(let f of j.frames){render(f);last=f.id;}document.querySelector('#status').textContent='Captured '+j.total+' | Retained '+j.retained+' / 64 | Lost edges '+j.lost_edges;}catch(e){document.querySelector('#status').textContent='Connection interrupted';}finally{busy=false;}}
setInterval(poll,1200);poll();
</script>)HTML";
void setup(){
 digitalWrite(TX_PIN,LOW);pinMode(TX_PIN,OUTPUT);Serial.begin(115200);pinMode(PIN,INPUT);WiFi.mode(WIFI_AP);WiFi.softAP("Philips-ESI","philips900");
 server.on("/",[]{server.send_P(200,"text/html",page);});
 server.on("/frames",exportFrames);
 server.on("/arm",HTTP_POST,[]{armed=true;armedAt=millis();server.send(200,"text/plain","Armed for one frame / 60 seconds");});
 server.on("/disarm",HTTP_POST,[]{armed=false;server.send(200,"text/plain","Disarmed");});
 server.on("/tx",HTTP_POST,transmit);
 server.on("/label",HTTP_POST,[]{String s=server.arg("value");if(!s.length()||s.length()>39){server.send(400,"text/plain","Label must be 1-39 bytes");return;}for(int i=0;i<labelCount;i++)if(s==labels[i]){label=i;server.send(200,"text/plain","OK");return;}if(labelCount>=32){server.send(400,"text/plain","Label limit reached; clear capture first");return;}label=labelCount++;s.toCharArray(labels[label],40);server.send(200,"text/plain","OK");});
 server.on("/timing",HTTP_POST,[]{int v=server.arg("value").toInt();if(v<300||v>600){server.send(400,"text/plain","Range 300-600 us");return;}half=v;server.send(200,"text/plain","OK");});
 server.on("/clear",HTTP_POST,[]{noInterrupts();tail=head;interrupts();active=false;discard=true;count=pos=0;label=0;labelCount=1;server.send(200,"text/plain","OK");});
 server.begin();last=micros();level=digitalRead(PIN);attachInterrupt(digitalPinToInterrupt(PIN),edge,CHANGE);
 Serial.println(WiFi.softAPIP());
}
void loop(){drain();server.handleClient();drain();yield();}
