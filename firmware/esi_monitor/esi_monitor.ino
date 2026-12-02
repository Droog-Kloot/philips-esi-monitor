#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
constexpr uint8_t PIN=14;
constexpr uint16_t Q=1024, N=200, P=96;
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
 server.sendContent("{\"version\":\"0.2\",\"lost_edges\":"+String(seenLost)+",\"total\":"+String(seq)+",\"retained\":"+String(count)+",\"frames\":[");
 bool first=true;uint16_t start=(pos+N-count)%N;
 for(int i=0;i<count;i++){const Frame& f=frames[(start+i)%N];if(f.id<=after)continue;if(!first)server.sendContent(",");first=false;server.sendContent(json(f));yield();}
 server.sendContent("]}");server.sendContent("");
}
const char page[] PROGMEM=R"HTML(
<!doctype html><meta name="viewport" content="width=device-width,initial-scale=1"><title>Philips ESI Monitor</title>
<style>body{font:15px system-ui;background:#111820;color:#e5edf5;margin:16px}button,input{padding:9px;margin:4px;background:#253747;color:white;border:1px solid #53677a;border-radius:5px}article{background:#1b2632;padding:12px;margin:8px 0;border-radius:8px}pre{white-space:pre-wrap;overflow-wrap:anywhere;color:#8ce5b0}svg{width:100%;height:65px}small{color:#aab8c6}</style>
<h1>Philips ESI Monitor v0.2</h1><p id="status">Connecting...</p>
<input id="label" maxlength="39" placeholder="Measurement label"><button onclick="setLabel()">Set label</button>
<input id="half" type="number" value="442" min="300" max="600"><button onclick="timing()">Set half-bit (us)</button>
<button onclick="paused=!paused;this.textContent=paused?'Resume':'Pause'">Pause</button>
<button onclick="location.href='/frames?download=1'">Download JSON</button><button onclick="clearAll()">Clear</button><main id="list"></main>
<script>
let last=0,paused=false,busy=false;
async function post(path,data){let r=await fetch(path,{method:'POST',body:new URLSearchParams(data)});if(!r.ok)alert(await r.text());}
async function setLabel(){await post('/label',{value:document.querySelector('#label').value});}
async function timing(){await post('/timing',{value:document.querySelector('#half').value});}
async function clearAll(){if(!confirm('Clear capture?'))return;await post('/clear',{});last=0;document.querySelector('#list').replaceChildren();}
function render(f){let a=document.createElement('article'),h=document.createElement('b');h.textContent='#'+f.id+' | Group '+f.group+' | '+f.label+' | '+f.hint;a.append(h);let p=document.createElement('pre');p.textContent=f.hex+'\nBits: '+f.bits+'\nOffset: '+f.offset+(f.truncated?' TRUNCATED':'');a.append(p);
let svg=document.createElementNS('http://www.w3.org/2000/svg','svg'),path=document.createElementNS(svg.namespaceURI,'path'),x=0,d='M0 50';for(let v of f.pulses){let y=v>0?8:50;d+=' V'+y+' H'+(x+=Math.abs(v));}svg.setAttribute('viewBox','0 0 '+Math.max(x,1)+' 60');svg.setAttribute('preserveAspectRatio','none');path.setAttribute('d',d);path.setAttribute('stroke','#8ce5b0');path.setAttribute('stroke-width','1.5');path.setAttribute('vector-effect','non-scaling-stroke');path.setAttribute('fill','none');svg.append(path);a.append(svg);document.querySelector('#list').prepend(a);while(document.querySelector('#list').children.length>200)document.querySelector('#list').lastChild.remove();}
async function poll(){if(paused||busy)return;busy=true;try{let r=await fetch('/frames?after='+last,{cache:'no-store'}),j=await r.json();if(j.total<last){last=0;document.querySelector('#list').replaceChildren();}for(let f of j.frames){render(f);last=f.id;}document.querySelector('#status').textContent='Captured '+j.total+' | Retained '+j.retained+' / 200 | Lost edges '+j.lost_edges;}catch(e){document.querySelector('#status').textContent='Connection interrupted';}finally{busy=false;}}
setInterval(poll,1200);poll();
</script>)HTML";
void setup(){
 Serial.begin(115200);pinMode(PIN,INPUT);WiFi.mode(WIFI_AP);WiFi.softAP("Philips-ESI","philips900");
 server.on("/",[]{server.send_P(200,"text/html",page);});
 server.on("/frames",exportFrames);
 server.on("/label",HTTP_POST,[]{String s=server.arg("value");if(!s.length()||s.length()>39){server.send(400,"text/plain","Label must be 1-39 bytes");return;}for(int i=0;i<labelCount;i++)if(s==labels[i]){label=i;server.send(200,"text/plain","OK");return;}if(labelCount>=32){server.send(400,"text/plain","Label limit reached; clear capture first");return;}label=labelCount++;s.toCharArray(labels[label],40);server.send(200,"text/plain","OK");});
 server.on("/timing",HTTP_POST,[]{int v=server.arg("value").toInt();if(v<300||v>600){server.send(400,"text/plain","Range 300-600 us");return;}half=v;server.send(200,"text/plain","OK");});
 server.on("/clear",HTTP_POST,[]{noInterrupts();tail=head;interrupts();active=false;discard=true;count=pos=0;label=0;labelCount=1;server.send(200,"text/plain","OK");});
 server.begin();last=micros();level=digitalRead(PIN);attachInterrupt(digitalPinToInterrupt(PIN),edge,CHANGE);
 Serial.println(WiFi.softAPIP());
}
void loop(){drain();server.handleClient();drain();yield();}
