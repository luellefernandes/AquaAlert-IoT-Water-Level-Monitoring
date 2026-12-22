#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

#define TRIG D5
#define ECHO D6
#define GREEN D1
#define YELLOW D2
#define RED D7
#define BUZZER D0

// If the buzzer sounds when it should be quiet, swap LOW and HIGH here
#define BUZZER_ON LOW
#define BUZZER_OFF HIGH

// Distance in cm from the sensor to the bottom of your empty container
const float DEPTH = 20.0;

ESP8266WebServer server(80);
int level = 0;
int oldLevel = 0;
int eta = -1;   // seconds until overflow, -1 = not rising
String state = "STARTING";

const char PAGE[] PROGMEM = R"=====(
<!DOCTYPE html>
<html><head>
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>DrainWatch</title>
<style>
body{font-family:sans-serif;text-align:center;background:#10202b;color:#fff;margin:0;padding:20px}
.tank{position:relative;width:180px;height:280px;margin:30px auto;border:5px solid #cfd8dc;border-top:0;border-radius:0 0 24px 24px;overflow:hidden}
.water{position:absolute;bottom:0;left:0;width:100%;height:0;background:var(--c);transition:height 1s,background .5s;--c:#2ecc71}
.water:before{content:"";position:absolute;left:0;top:-10px;width:100%;height:10px;background:radial-gradient(circle at 20px 20px,var(--c) 20px,transparent 21px);background-size:40px 20px;animation:wave 1s linear infinite}
@keyframes wave{to{background-position:40px 0}}
.num{position:absolute;width:100%;top:120px;font-size:42px;font-weight:bold;text-shadow:0 2px 6px #000}
</style></head><body>
<h1>DrainWatch</h1>
<div class="tank"><div class="water" id="w"></div><div class="num" id="n">--</div></div>
<h2 id="s">Connecting...</h2>
<p id="e"></p>
<script>
function update(){
  fetch('/data').then(function(r){return r.json()}).then(function(d){
    var c = d.state=='DANGER' ? '#e74c3c' : d.state=='WARNING' ? '#f1c40f' : '#2ecc71';
    var w = document.getElementById('w');
    w.style.height = d.level + '%';
    w.style.setProperty('--c', c);
    document.getElementById('n').textContent = d.level + '%';
    document.getElementById('s').textContent = d.state;
    document.getElementById('e').textContent = d.eta >= 0 ? 'May overflow in about ' + d.eta + ' s' : '';
  }).catch(function(){
    document.getElementById('s').textContent = 'No connection';
  });
}
setInterval(update, 1000);
update();
</script>
</body></html>
)=====";

void showPage() {
  server.send_P(200, "text/html", PAGE);
}

void sendData() {
  String json = "{\"level\":" + String(level) + ",\"state\":\"" + state + "\",\"eta\":" + String(eta) + "}";
  server.send(200, "application/json", json);
}

float readDistance() {
  digitalWrite(TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG, LOW);
  long t = pulseIn(ECHO, HIGH, 30000);
  if (t == 0) return -1;
  return t * 0.0343 / 2;
}

// Takes 5 readings and picks the middle one
float readStable() {
  float r[5];
  for (int i = 0; i < 5; i++) {
    r[i] = readDistance();
    delay(30);
  }
  for (int i = 0; i < 4; i++)
    for (int j = i + 1; j < 5; j++)
      if (r[j] < r[i]) { float x = r[i]; r[i] = r[j]; r[j] = x; }
  return r[2];
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);
  pinMode(GREEN, OUTPUT);
  pinMode(YELLOW, OUTPUT);
  pinMode(RED, OUTPUT);
  digitalWrite(BUZZER, BUZZER_OFF);
  pinMode(BUZZER, OUTPUT);

  WiFi.softAP("DrainWatch", "drain1234");
  server.on("/", showPage);
  server.on("/data", sendData);
  server.begin();
}

void loop() {
  server.handleClient();

  static unsigned long last = 0;
  static unsigned long lastRise = 0;
  if (millis() - last < 1000) return;
  last = millis();

  float d = readStable();
  if (d < 0) {
    state = "SENSOR ERROR";
    eta = -1;
    digitalWrite(GREEN, LOW);
    digitalWrite(YELLOW, LOW);
    digitalWrite(RED, LOW);
    digitalWrite(BUZZER, BUZZER_OFF);
    Serial.println("No echo, check sensor wiring");
    return;
  }

  level = constrain((int)((DEPTH - d) * 100 / DEPTH), 0, 100);

  // Every 5 seconds, check how fast the water is rising
  if (millis() - lastRise >= 5000) {
    float rate = (level - oldLevel) * 1000.0 / (millis() - lastRise);
    eta = (rate > 0.5 && level < 100) ? (int)((100 - level) / rate) : -1;
    oldLevel = level;
    lastRise = millis();
  }

  if (level >= 80) state = "DANGER";
  else if (level >= 50) state = "WARNING";
  else state = "SAFE";

  digitalWrite(GREEN, state == "SAFE");
  digitalWrite(YELLOW, state == "WARNING");
  digitalWrite(RED, state == "DANGER");

  if (state == "DANGER") {
    digitalWrite(BUZZER, BUZZER_ON);
    delay(200);
    digitalWrite(BUZZER, BUZZER_OFF);
  }

  Serial.println("Distance: " + String(d) + " cm, Level: " + String(level) + "%, " + state);
}

this was the code i upploded on ardiono
