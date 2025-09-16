
#define BLYNK_TEMPLATE_ID "TMPL2cxiAnJ24"
#define BLYNK_TEMPLATE_NAME "Tiago"
#define BLYNK_AUTH_TOKEN  "IhP2qYNcQSKr9UFweUqb50av5YAtHka0"

// Bibliotecas
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <AccelStepper.h>
#include <WidgetRTC.h>
#include <WiFiManager.h>
#include <time.h>   // para getLocalTime / configTime

// Variáveis
BlynkTimer timer;
WidgetRTC rtc;

#define DIR_PIN  2
#define STEP_PIN 4
#define EN_PIN   21   // ajuste para o pino que você vai usar no EN do driver
#define MOTOR_INTERFACE_TYPE 1
AccelStepper motor(MOTOR_INTERFACE_TYPE, STEP_PIN, DIR_PIN);

int estadoBotao = 0;
int menuOpcao = 0;
String horarios[3] = {"", "", ""}; // V2, V3, V4

// guarda o último dia (day of year) em que cada horário foi executado
int lastRunDay[3] = {-1, -1, -1};

// ===== BLYNK CONNECTED =====
BLYNK_CONNECTED() {
  rtc.begin();                          
  Blynk.syncVirtual(V0);                
  Blynk.syncVirtual(V1);                
  Blynk.syncVirtual(V2);                
  Blynk.syncVirtual(V3);
  Blynk.syncVirtual(V4);
  Serial.println("Blynk conectado e dados sincronizados.");
}

// ===== HANDLERS BLYNK =====
BLYNK_WRITE(V0) {
  estadoBotao = param.asInt();
  Serial.println(estadoBotao ? "Sistema LIGADO" : "Sistema DESLIGADO");
}

BLYNK_WRITE(V1) {
  menuOpcao = param.asInt();
  Serial.print("Nível: "); Serial.println(menuOpcao);
}

// padroniza entrada: trim + '.' -> ':'
BLYNK_WRITE(V2) { 
  String s = param.asStr(); 
  s.trim();
  if (s.toInt() > 2400) { 
    int total = s.toInt();
    int h = total / 3600;
    int m = (total % 3600) / 60;
    char buf[6];
    sprintf(buf, "%02d:%02d", h, m);
    s = String(buf);
  }
  s.replace('.', ':'); 
  horarios[0] = s; 
  Serial.println("Horario1: " + horarios[0]); 
}

BLYNK_WRITE(V3) { 
  String s = param.asStr(); 
  s.trim();
  if (s.toInt() > 2400) {
    int total = s.toInt();
    int h = total / 3600;
    int m = (total % 3600) / 60;
    char buf[6];
    sprintf(buf, "%02d:%02d", h, m);
    s = String(buf);
  }
  s.replace('.', ':'); 
  horarios[1] = s; 
  Serial.println("Horario2: " + horarios[1]); 
}

BLYNK_WRITE(V4) { 
  String s = param.asStr(); 
  s.trim();
  if (s.toInt() > 2400) {
    int total = s.toInt();
    int h = total / 3600;
    int m = (total % 3600) / 60;
    char buf[6];
    sprintf(buf, "%02d:%02d", h, m);
    s = String(buf);
  }
  s.replace('.', ':'); 
  horarios[2] = s; 
  Serial.println("Horario3: " + horarios[2]); 
}

// ===== MOVIMENTO =====
void alimentar() {
  if (!estadoBotao) return;
  Serial.println("Iniciando Alimentação...");

  // define quantos passos rodar conforme nível
  int passos = (menuOpcao==0) ? 3200 : (menuOpcao==1) ? 6400 : 12800;

  motor.enableOutputs();        
  motor.moveTo(motor.currentPosition() + passos);

  // roda o motor na velocidade configurada
  while (motor.distanceToGo() != 0) {
    motor.run();
  }

  motor.disableOutputs();      
  Serial.println("Alimentação concluída!");
}

// ===== UTIL: converte "H:MM" ou "HH:MM" em minutos do dia =====
int strToMinutes(const String& h) {
  String t = h; t.trim(); t.replace('.', ':');
  int p = t.indexOf(':'); if (p < 0) return -1;
  int hh = t.substring(0, p).toInt();
  int mm = t.substring(p + 1).toInt();
  if (hh < 0 || hh > 23 || mm < 0 || mm > 59) return -1;
  return hh * 60 + mm;
}

void checarHorarios() {
  if (!estadoBotao) return;

  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("getLocalTime() falhou — sem hora NTP.");
    return;
  }

  int minutosAtuais = timeinfo.tm_hour * 60 + timeinfo.tm_min;
  int diaDoAno = timeinfo.tm_yday; // 0..365
  Serial.printf("Hora atual: %02d:%02d  (%d min), diaDoAno: %d\n", timeinfo.tm_hour, timeinfo.tm_min, minutosAtuais, diaDoAno);

  for (int i = 0; i < 3; i++) {
    int minutosConfig = strToMinutes(horarios[i]);
    if (minutosConfig < 0) continue;
    Serial.printf("  Verificando Horario[%d] = %s (%d)\n", i, horarios[i].c_str(), minutosConfig);

    if (abs(minutosAtuais - minutosConfig) <= 1 && lastRunDay[i] != diaDoAno) {
      Serial.println("  -> MATCH! executando alimentar()");
      alimentar();
      lastRunDay[i] = diaDoAno;  
      break; 
    }
  }
}

// ===== SETUP =====
void setup() {
  Serial.begin(115200);

  WiFiManager wm;
  bool res = wm.autoConnect("PetFeeder_Config");
  if (!res) {
    Serial.println("WiFiManager falhou, reiniciando...");
    ESP.restart();
  }
  Serial.println("Wi-Fi conectado.");

  configTime(-3 * 3600, 0, "pool.ntp.org", "time.nist.gov");

  struct tm ti;
  int tries = 0;
  while (!getLocalTime(&ti) && tries < 10) {
    Serial.println("Aguardando NTP...");
    delay(500);
    tries++;
  }
  if (getLocalTime(&ti)) {
    Serial.printf("Hora NTP obtida: %02d:%02d:%02d\n", ti.tm_hour, ti.tm_min, ti.tm_sec);
  } else {
    Serial.println("Não obteve hora NTP — checar conexão.");
  }

  Blynk.config(BLYNK_AUTH_TOKEN);
  Blynk.connect();

  // Motor mais rápido e com aceleração maior
  motor.setMaxSpeed(8000);       // até 8000 passos/s (~150 rpm em 1/16 microstepping)
  motor.setAcceleration(3000);   // aceleração maior para não demorar a embalar

  motor.setEnablePin(EN_PIN);
  motor.setPinsInverted(false, true, true); 
  motor.disableOutputs(); 

  timer.setInterval(15000L, checarHorarios);

  Serial.println("Setup concluído.");
}

// ===== LOOP =====
void loop() {
  Blynk.run();
  timer.run();
}
