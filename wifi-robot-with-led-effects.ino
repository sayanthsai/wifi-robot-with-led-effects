#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <FastLED.h>
#include <ESP32Servo.h>

const char* ssid     = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";
AsyncWebServer server(80);

const int r_pwm1 = 23, l_pwm1 = 22;
const int r_pwm2 = 33, l_pwm2 = 32;
const int HEAD_LEFT_PIN = 18, HEAD_RIGHT_PIN = 19;

// ── Servo (360° continuous rotation) ───────────────────────────────────
#define SERVO_PIN     21
#define SERVO_STOP    90    // tune to 91-94 if servo creeps at idle
#define SERVO_CW     30    // clockwise   (lower  = faster)
#define SERVO_CCW    20    // counter-CW  (higher = faster)
#define SERVO_BURST  50    // ms per button tap

Servo  armServo;
bool   servoRunning = false;

// ── LEDs ───────────────────────────────────────────────────────────────
#define LED_PIN     15
#define NUM_LEDS    24
#define LED_TYPE    WS2812B
#define COLOR_ORDER GRB

CRGB    leds[NUM_LEDS];
uint8_t ledBrightness = 128;
CRGB    ledColor      = CRGB::Blue;
String  ledEffect     = "solid";
uint8_t effectStep    = 0;

// ── Motor helpers ───────────────────────────────────────────────────────
void stopMotors() {
  analogWrite(l_pwm1,0); analogWrite(r_pwm1,0);
  analogWrite(l_pwm2,0); analogWrite(r_pwm2,0);
}
void stopHead() {
  digitalWrite(HEAD_LEFT_PIN,LOW); digitalWrite(HEAD_RIGHT_PIN,LOW);
}

// ── LED tick ────────────────────────────────────────────────────────────
void tickLEDs() {
  if      (ledEffect=="solid")   { fill_solid(leds,NUM_LEDS,ledColor); }
  else if (ledEffect=="rainbow") { fill_rainbow(leds,NUM_LEDS,effectStep,255/NUM_LEDS); effectStep++; }
  else if (ledEffect=="chase")   { fadeToBlackBy(leds,NUM_LEDS,80); leds[effectStep%NUM_LEDS]=ledColor; effectStep++; }
  else if (ledEffect=="pulse")   { fill_solid(leds,NUM_LEDS,ledColor); FastLED.setBrightness(beatsin8(60,20,255)); FastLED.show(); return; }
  else                           { fill_solid(leds,NUM_LEDS,CRGB::Black); }
  FastLED.setBrightness(ledBrightness);
  FastLED.show();
}

// ── Servo burst task ────────────────────────────────────────────────────
// param: 1 = CW, -1 = CCW
void servoTask(void* param) {
  int dir = (int)(intptr_t)param;
  armServo.write(dir == 1 ? SERVO_CW : SERVO_CCW);
  delay(SERVO_BURST);
  armServo.write(SERVO_STOP);
  servoRunning = false;
  vTaskDelete(NULL);
}

// ── HTML page ───────────────────────────────────────────────────────────
String buildPage() {
  String h = "";
  h += "<!DOCTYPE html><html><head>";
  h += "<meta charset='UTF-8'><meta name='viewport' content='width=device-width,initial-scale=1'>";
  h += "<title>ROBOT</title>";
  h += "<link href='https://fonts.googleapis.com/css2?family=Orbitron:wght@700;900&family=Share+Tech+Mono&display=swap' rel='stylesheet'>";
  h += "<style>";
  h += ":root{--bg:#080c14;--panel:#0d1420;--border:#1a2a4a;--ac:#00d4ff;--ac2:#ff6b35;--gr:#00ff88;--rd:#ff2d55;--tx:#c8e0ff;--dm:#3a5080;--gld:#ffd700;}";
  h += "*{margin:0;padding:0;box-sizing:border-box;}";
  h += "body{background:var(--bg);color:var(--tx);font-family:'Share Tech Mono',monospace;min-height:100vh;}";
  h += "header{padding:14px 18px;border-bottom:1px solid var(--border);display:flex;align-items:center;justify-content:space-between;background:rgba(13,20,32,.95);position:sticky;top:0;z-index:10;}";
  h += ".logo{font-family:'Orbitron',sans-serif;font-weight:900;font-size:1.2rem;letter-spacing:.2em;color:var(--ac);text-shadow:0 0 12px var(--ac);}";
  h += ".dot{width:9px;height:9px;border-radius:50%;background:var(--gr);box-shadow:0 0 8px var(--gr);animation:pu 2s infinite;}";
  h += "@keyframes pu{0%,100%{opacity:1}50%{opacity:.3}}";
  h += ".sw{display:flex;align-items:center;gap:7px;font-size:.7rem;color:var(--dm);}";
  h += "main{max-width:480px;margin:0 auto;padding:16px 12px 40px;display:flex;flex-direction:column;gap:16px;}";
  h += ".tel{display:grid;grid-template-columns:repeat(4,1fr);gap:7px;}";
  h += ".tc{background:var(--bg);border:1px solid var(--border);border-radius:8px;padding:9px 5px;text-align:center;}";
  h += ".tv{font-family:'Orbitron',sans-serif;font-size:.85rem;color:var(--ac);display:block;}";
  h += ".tl{font-size:.55rem;color:var(--dm);letter-spacing:.1em;margin-top:3px;display:block;}";
  h += ".pn{background:var(--panel);border:1px solid var(--border);border-radius:12px;padding:15px;position:relative;overflow:hidden;}";
  h += ".pn::before{content:'';position:absolute;top:0;left:0;right:0;height:2px;background:linear-gradient(90deg,transparent,var(--ac),transparent);}";
  h += ".pn.gld::before{background:linear-gradient(90deg,transparent,var(--gld),transparent);}";
  h += ".pt{font-family:'Orbitron',sans-serif;font-size:.6rem;letter-spacing:.2em;color:var(--dm);margin-bottom:13px;text-transform:uppercase;}";
  h += ".dg{display:grid;grid-template-columns:repeat(3,1fr);gap:7px;max-width:240px;margin:0 auto;}";
  h += ".sp{visibility:hidden;}";
  h += ".btn{border:none;border-radius:9px;cursor:pointer;font-family:'Orbitron',sans-serif;font-weight:700;display:flex;align-items:center;justify-content:center;transition:all .1s;user-select:none;touch-action:none;position:relative;overflow:hidden;}";
  h += ".btn::after{content:'';position:absolute;inset:0;background:rgba(255,255,255,.13);opacity:0;border-radius:inherit;}";
  h += ".btn.pr::after{opacity:1;}";
  h += ".bd{background:linear-gradient(145deg,#0a2040,#0d2d55);border:1px solid var(--ac);color:var(--ac);font-size:1.3rem;height:68px;box-shadow:0 0 8px rgba(0,212,255,.1);}";
  h += ".bd.pr{box-shadow:0 0 18px rgba(0,212,255,.5);transform:scale(.96);}";
  h += ".bs{background:linear-gradient(145deg,#2a0814,#3d0d1c);border:1px solid var(--rd);color:var(--rd);font-size:.95rem;height:68px;}";
  h += ".bs.pr{box-shadow:0 0 18px rgba(255,45,85,.5);transform:scale(.96);}";
  h += ".hg{display:grid;grid-template-columns:1fr auto 1fr;gap:9px;align-items:center;}";
  h += ".bh{background:linear-gradient(145deg,#1a1a0a,#2a2a10);border:1px solid var(--ac2);color:var(--ac2);font-size:.95rem;height:56px;}";
  h += ".bh.pr{box-shadow:0 0 18px rgba(255,107,53,.5);transform:scale(.96);}";
  h += ".sg{display:grid;grid-template-columns:1fr auto 1fr;gap:9px;align-items:center;}";
  h += ".bg{background:linear-gradient(145deg,#1a1400,#2e2400);border:2px solid var(--gld);color:var(--gld);font-size:1rem;height:68px;border-radius:9px;cursor:pointer;font-family:'Orbitron',sans-serif;font-weight:700;display:flex;align-items:center;justify-content:center;transition:all .12s;width:100%;}";
  h += ".bg:active{box-shadow:0 0 22px rgba(255,215,0,.55);transform:scale(.96);}";
  h += ".bg.busy{opacity:.4;pointer-events:none;}";
  h += ".sk-info{font-size:.62rem;color:var(--dm);text-align:center;margin-top:9px;}";
  h += ".hl{text-align:center;font-size:.6rem;color:var(--dm);}";
  h += ".lb{width:100%;height:36px;border-radius:7px;border:1px solid var(--border);margin-bottom:13px;background:#00f;transition:background .3s;box-shadow:0 0 20px #00f8;}";
  h += ".lr{display:flex;align-items:center;gap:9px;margin-bottom:11px;}";
  h += ".lr label{font-size:.68rem;color:var(--dm);min-width:72px;}";
  h += "input[type=color]{width:42px;height:32px;border:none;border-radius:6px;cursor:pointer;padding:0;}";
  h += ".cps{display:flex;gap:5px;flex-wrap:wrap;}";
  h += ".cp{width:26px;height:26px;border-radius:50%;border:2px solid transparent;cursor:pointer;transition:all .15s;}";
  h += ".cp:hover,.cp.on{border-color:#fff;transform:scale(1.15);}";
  h += "input[type=range]{flex:1;-webkit-appearance:none;height:5px;border-radius:3px;outline:none;cursor:pointer;background:linear-gradient(90deg,var(--ac) var(--p,50%),var(--border) var(--p,50%));}";
  h += "input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:17px;height:17px;border-radius:50%;background:var(--ac);box-shadow:0 0 7px var(--ac);cursor:pointer;}";
  h += ".rv{font-family:'Orbitron',sans-serif;font-size:.78rem;color:var(--ac);min-width:34px;text-align:right;}";
  h += ".eg{display:grid;grid-template-columns:repeat(5,1fr);gap:5px;margin-top:4px;}";
  h += ".ex{height:36px;border:1px solid var(--border);background:var(--bg);color:var(--dm);border-radius:7px;cursor:pointer;font-family:'Share Tech Mono',monospace;font-size:.68rem;transition:all .15s;}";
  h += ".ex:hover{border-color:var(--ac);color:var(--ac);}";
  h += ".ex.on{border-color:var(--ac);color:var(--ac);background:rgba(0,212,255,.08);box-shadow:0 0 9px rgba(0,212,255,.2);}";
  h += ".xo{border-color:var(--rd)!important;}";
  h += ".xo:hover,.xo.on{color:var(--rd)!important;box-shadow:0 0 9px rgba(255,45,85,.2)!important;}";
  h += "</style></head><body>";

  h += "<header><div class='logo'>ROBOT&nbsp;CTRL</div><div class='sw'><div class='dot'></div>ONLINE</div></header>";
  h += "<main>";

  // telemetry
  h += "<div class='tel'>";
  h += "<div class='tc'><span class='tv' id='td'>IDLE</span><span class='tl'>DRIVE</span></div>";
  h += "<div class='tc'><span class='tv' id='th'>CTR</span><span class='tl'>HEAD</span></div>";
  h += "<div class='tc'><span class='tv' id='tl'>ON</span><span class='tl'>LEDS</span></div>";
  h += "<div class='tc'><span class='tv' id='ts'>READY</span><span class='tl'>ARM</span></div>";
  h += "</div>";

  // drive
  h += "<div class='pn'><div class='pt'>&#9654; Drive</div><div class='dg'>";
  h += "<div class='sp'></div><button class='btn bd' data-dir='forward'>&#8593;</button><div class='sp'></div>";
  h += "<button class='btn bd' data-dir='left'>&#8592;</button><button class='btn bs' data-dir='stop'>&#9632;</button><button class='btn bd' data-dir='right'>&#8594;</button>";
  h += "<div class='sp'></div><button class='btn bd' data-dir='backward'>&#8595;</button><div class='sp'></div>";
  h += "</div></div>";

  // head
  h += "<div class='pn'><div class='pt'>&#9654; Head Control</div><div class='hg'>";
  h += "<button class='btn bh' id='hl'>&#9664; LEFT</button><div class='hl'>PAN</div><button class='btn bh' id='hr'>RIGHT &#9654;</button>";
  h += "</div></div>";

  // arm servo panel
  h += "<div class='pn gld'><div class='pt'>&#9654; Arm Servo &mdash; each tap = " + String(SERVO_BURST) + " ms</div>";
  h += "<div class='sg'>";
  h += "<button class='bg' id='scw'  onclick='tapServo(\"cw\" )'>&#8635; CW</button>";
  h += "<div class='hl'>TAP</div>";
  h += "<button class='bg' id='sccw' onclick='tapServo(\"ccw\")'>CCW &#8634;</button>";
  h += "</div>";
  h += "<div class='sk-info' id='sinfo'>Tap to spin &mdash; tap again after it stops to queue another burst</div>";
  h += "</div>";

  // LEDs
  h += "<div class='pn'><div class='pt'>&#9654; WS2812 LEDs</div>";
  h += "<div class='lb' id='bar'></div>";
  h += "<div class='lr'><label>Color</label>";
  h += "<input type='color' id='cpick' value='#0000ff' oninput='pick(this.value)'>";
  h += "<div class='cps'>";
  h += "<div class='cp on' style='background:#0000ff' data-c='#0000ff'></div>";
  h += "<div class='cp' style='background:#ff0000' data-c='#ff0000'></div>";
  h += "<div class='cp' style='background:#00ff00' data-c='#00ff00'></div>";
  h += "<div class='cp' style='background:#ffffff' data-c='#ffffff'></div>";
  h += "<div class='cp' style='background:#ff6600' data-c='#ff6600'></div>";
  h += "<div class='cp' style='background:#ff00ff' data-c='#ff00ff'></div>";
  h += "<div class='cp' style='background:#00ffff' data-c='#00ffff'></div>";
  h += "<div class='cp' style='background:#ffff00' data-c='#ffff00'></div>";
  h += "</div></div>";
  h += "<div class='lr'><label>Brightness</label>";
  h += "<input type='range' id='bsl' min='0' max='255' value='128' oninput='bright(this.value)' style='--p:50%'>";
  h += "<span class='rv' id='bv'>128</span></div>";
  h += "<div class='eg'>";
  h += "<button class='ex on' onclick='fx(\"solid\",this)'>SOLID</button>";
  h += "<button class='ex' onclick='fx(\"rainbow\",this)'>RNBW</button>";
  h += "<button class='ex' onclick='fx(\"chase\",this)'>CHASE</button>";
  h += "<button class='ex' onclick='fx(\"pulse\",this)'>PULSE</button>";
  h += "<button class='ex xo' onclick='fx(\"off\",this)'>OFF</button>";
  h += "</div></div>";

  h += "</main><script>";

  // drive
  h += "var DL={forward:'FWD',backward:'REV',left:'LEFT',right:'RIGHT',stop:'IDLE'};";
  h += "document.querySelectorAll('.bd,.bs').forEach(function(b){";
  h += "  b.addEventListener('pointerdown',function(e){e.preventDefault();fetch('/move?direction='+b.dataset.dir);b.classList.add('pr');document.getElementById('td').textContent=DL[b.dataset.dir];});";
  h += "  var rel=function(){if(!b.classList.contains('pr'))return;fetch('/move?direction=stop');b.classList.remove('pr');document.getElementById('td').textContent='IDLE';};";
  h += "  b.addEventListener('pointerup',rel);b.addEventListener('pointerleave',rel);";
  h += "});";

  // head
  h += "function bindH(el,dir,lbl){";
  h += "  el.addEventListener('pointerdown',function(e){e.preventDefault();fetch('/head?dir='+dir);el.classList.add('pr');document.getElementById('th').textContent=lbl;});";
  h += "  var s=function(){if(!el.classList.contains('pr'))return;fetch('/head?dir=stop');el.classList.remove('pr');document.getElementById('th').textContent='CTR';};";
  h += "  el.addEventListener('pointerup',s);el.addEventListener('pointerleave',s);";
  h += "}";
  h += "bindH(document.getElementById('hl'),'left','L');";
  h += "bindH(document.getElementById('hr'),'right','R');";

  // servo tap — locks both buttons for BURST ms, one burst at a time
  h += "var BURST=" + String(SERVO_BURST) + ";";
  h += "var sLocked=false;";
  h += "function tapServo(dir){";
  h += "  if(sLocked)return;";
  h += "  sLocked=true;";
  h += "  var cw=document.getElementById('scw');";
  h += "  var ccw=document.getElementById('sccw');";
  h += "  cw.classList.add('busy');ccw.classList.add('busy');";
  h += "  document.getElementById('ts').textContent=dir==='cw'?'CW':'CCW';";
  h += "  document.getElementById('sinfo').textContent='Running\u2026 '+BURST+' ms';";
  h += "  fetch('/servo?dir='+dir);";
  h += "  setTimeout(function(){";
  h += "    sLocked=false;";
  h += "    cw.classList.remove('busy');ccw.classList.remove('busy');";
  h += "    document.getElementById('ts').textContent='READY';";
  h += "    document.getElementById('sinfo').textContent='Tap to spin \u2014 tap again to queue another burst';";
  h += "  },BURST+100);";
  h += "}";

  // LEDs
  h += "var cur='#0000ff';";
  h += "function h2r(h){return{r:parseInt(h.slice(1,3),16),g:parseInt(h.slice(3,5),16),b:parseInt(h.slice(5,7),16)};}";
  h += "function upBar(h){var b=document.getElementById('bar');b.style.background=h;b.style.boxShadow='0 0 22px '+h+'99';}";
  h += "function pick(h){cur=h;document.getElementById('cpick').value=h;document.querySelectorAll('.cp').forEach(function(c){c.classList.toggle('on',c.dataset.c===h);});upBar(h);var c=h2r(h);fetch('/led?r='+c.r+'&g='+c.g+'&b='+c.b);document.getElementById('tl').textContent='ON';}";
  h += "document.querySelectorAll('.cp').forEach(function(c){c.addEventListener('click',function(){pick(c.dataset.c);});});";
  h += "function bright(v){document.getElementById('bv').textContent=v;document.getElementById('bsl').style.setProperty('--p',Math.round(v/255*100)+'%');fetch('/brightness?val='+v);}";
  h += "function fx(n,btn){document.querySelectorAll('.ex').forEach(function(b){b.classList.remove('on');});btn.classList.add('on');fetch('/effect?name='+n);if(n==='off'){document.getElementById('tl').textContent='OFF';document.getElementById('bar').style.background='#111';document.getElementById('bar').style.boxShadow='none';}else{document.getElementById('tl').textContent=n.toUpperCase();upBar(cur);}}";
  h += "upBar(cur);";
  h += "</script></body></html>";
  return h;
}

// ── Setup ───────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(9600);

  pinMode(r_pwm1,OUTPUT); pinMode(l_pwm1,OUTPUT);
  pinMode(r_pwm2,OUTPUT); pinMode(l_pwm2,OUTPUT);
  stopMotors();

  pinMode(HEAD_LEFT_PIN,OUTPUT); pinMode(HEAD_RIGHT_PIN,OUTPUT);
  stopHead();

  // ── BOOT-SPIN FIX ──────────────────────────────────────────────────
  // GPIO floats on boot → servo sees random signal → spins.
  // Driving the pin LOW first starves the servo of any valid pulse
  // so it stays still until we deliberately send STOP.
  pinMode(SERVO_PIN, OUTPUT);
  digitalWrite(SERVO_PIN, LOW);   // no pulse = servo idles
  delay(100);                     // 100 ms with no pulse, servo stops

  ESP32PWM::allocateTimer(0);
  armServo.setPeriodHertz(50);
  armServo.attach(SERVO_PIN, 500, 2400);
  armServo.write(SERVO_STOP);     // first real pulse is the stop pulse
  delay(300);                     // hold stop long enough for servo to park
  // ── END BOOT-SPIN FIX ──────────────────────────────────────────────

  FastLED.addLeds<LED_TYPE,LED_PIN,COLOR_ORDER>(leds,NUM_LEDS).setCorrection(TypicalLEDStrip);
  FastLED.setBrightness(ledBrightness);
  fill_solid(leds,NUM_LEDS,ledColor);
  FastLED.show();

  WiFi.begin(ssid,password);
  while(WiFi.status()!=WL_CONNECTED){delay(1000);Serial.print(".");}
  Serial.println("\nIP: "+WiFi.localIP().toString());

  server.on("/",HTTP_GET,[](AsyncWebServerRequest *req){
    req->send(200,"text/html",buildPage());
  });

  server.on("/move",HTTP_GET,[](AsyncWebServerRequest *req){
    String d=req->getParam("direction")->value();
    if(d=="forward")      {analogWrite(l_pwm1,100);analogWrite(r_pwm1,0);  analogWrite(l_pwm2,0);  analogWrite(r_pwm2,100);}
    else if(d=="backward"){analogWrite(l_pwm1,0);  analogWrite(r_pwm1,100);analogWrite(l_pwm2,100);analogWrite(r_pwm2,0);}
    else if(d=="left")    {analogWrite(l_pwm1,100);analogWrite(r_pwm1,0);  analogWrite(l_pwm2,100);analogWrite(r_pwm2,0);}
    else if(d=="right")   {analogWrite(l_pwm1,0);  analogWrite(r_pwm1,100);analogWrite(l_pwm2,0);  analogWrite(r_pwm2,100);}
    else                  {stopMotors();}
    req->send(200,"text/plain","OK");
  });

  server.on("/head",HTTP_GET,[](AsyncWebServerRequest *req){
    String d=req->getParam("dir")->value();
    if(d=="left")      {digitalWrite(HEAD_LEFT_PIN,HIGH);digitalWrite(HEAD_RIGHT_PIN,LOW);}
    else if(d=="right"){digitalWrite(HEAD_LEFT_PIN,LOW); digitalWrite(HEAD_RIGHT_PIN,HIGH);}
    else               {stopHead();}
    req->send(200,"text/plain","OK");
  });

  // ── Servo: one tap = one SERVO_BURST ms run, then auto-stop ──────────
  server.on("/servo",HTTP_GET,[](AsyncWebServerRequest *req){
    if(!servoRunning){
      String d = req->getParam("dir")->value();
      int direction = (d == "cw") ? 1 : -1;
      servoRunning = true;
      xTaskCreate(servoTask,"srv",2048,(void*)(intptr_t)direction,1,NULL);
    }
    req->send(200,"text/plain","OK");
  });

  server.on("/led",HTTP_GET,[](AsyncWebServerRequest *req){
    ledColor=CRGB(req->getParam("r")->value().toInt(),req->getParam("g")->value().toInt(),req->getParam("b")->value().toInt());
    if(ledEffect=="off")ledEffect="solid";
    req->send(200,"text/plain","OK");
  });

  server.on("/brightness",HTTP_GET,[](AsyncWebServerRequest *req){
    ledBrightness=constrain(req->getParam("val")->value().toInt(),0,255);
    req->send(200,"text/plain","OK");
  });

  server.on("/effect",HTTP_GET,[](AsyncWebServerRequest *req){
    ledEffect=req->getParam("name")->value();
    effectStep=0;
    req->send(200,"text/plain","OK");
  });

  server.begin();
}

void loop(){
  tickLEDs();
  delay(30);
}
