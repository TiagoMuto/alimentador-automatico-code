#define BLYNK_TEMPLATE_ID "TMPL2cxiAnJ24"
#define BLYNK_TEMPLATE_NAME "Tiago"
#define BLYNK_AUTH_TOKEN  "IhP2qYNcQSKr9UFweUqb50av5YAtHka0"

// Bibliotecas necessárias
#include <WiFi.h>
#include <WiFiClient.h>
#include <BlynkSimpleEsp32.h>
#include <AccelStepper.h>
#include <WidgetRTC.h>
#include <WiFiManager.h>
#include <time.h>   // usado para pegar a hora do NTP (internet)

// Variáveis globais
BlynkTimer timer;
WidgetRTC rtc;

// Configuração dos pinos ligados ao driver do motor de passo
#define DIR_PIN  2
#define STEP_PIN 4
#define EN_PIN   21   // pino usado para habilitar/desabilitar o driver
#define MOTOR_INTERFACE_TYPE 1
AccelStepper motor(MOTOR_INTERFACE_TYPE, STEP_PIN, DIR_PIN);

int estadoBotao = 0;             // indica se o sistema está ligado ou desligado
int menuOpcao = 0;               // nível de alimento escolhido no app
String horarios[3] = {"", "", ""}; // até 3 horários de alimentação (vindos do app)

// guarda o último dia em que cada horário foi executado
int lastRunDay[3] = {-1, -1, -1};

// ===== QUANDO CONECTA AO BLYNK =====
BLYNK_CONNECTED() {
  rtc.begin();                          
  Blynk.syncVirtual(V0); // botão ligar/desligar
  Blynk.syncVirtual(V1); // menu de quantidade
  Blynk.syncVirtual(V2); // horário 1
  Blynk.syncVirtual(V3); // horário 2
  Blynk.syncVirtual(V4); // horário 3
  Serial.println("Blynk conectado e dados sincronizados.");
}

// ===== HANDLERS DO BLYNK =====
BLYNK_WRITE(V0) {
  estadoBotao = param.asInt();
  Serial.println(estadoBotao ? "Sistema LIGADO" : "Sistema DESLIGADO");
}

BLYNK_WRITE(V1) {
  menuOpcao = param.asInt();
  Serial.print("Nível: "); Serial.println(menuOpcao);
}

// Recebe o horário 1 no formato HH:mm
BLYNK_WRITE(V2) { 
  String s = param.asStr(); 
  s.trim();
  horarios[0] = s; 
  Serial.println("Horario1: " + horarios[0]); 
}

// Recebe o horário 2 no formato HH:mm
BLYNK_WRITE(V3) { 
  String s = param.asStr(); 
  s.trim();
  horarios[1] = s; 
  Serial.println("Horario2: " + horarios[1]); 
}

// Recebe o horário 3 no formato HH:mm
BLYNK_WRITE(V4) { 
  String s = param.asStr(); 
  s.trim();
  horarios[2] = s; 
  Serial.println("Horario3: " + horarios[2]); 
}

// ===== FUNÇÃO PARA MOVER O MOTOR =====
void alimentar() {
  if (!estadoBotao) return; // só funciona se o sistema estiver ligado
  Serial.println("Iniciando Alimentação...");

  // define quantos passos o motor vai girar de acordo com a opção escolhida no app
  int passos = (menuOpcao==0) ? 3200 : (menuOpcao==1) ? 6400 : 12800;

  motor.enableOutputs();        
  motor.moveTo(motor.currentPosition() + passos);

  // mantém o motor girando até completar a quantidade de passos
  while (motor.distanceToGo() != 0) {
    motor.run();
  }

  motor.disableOutputs();      
  Serial.println("Alimentação concluída!");
}

// ===== FUNÇÃO QUE CONVERTE "HH:mm" EM MINUTOS DO DIA =====
int strToMinutes(const String& h) {
  String t = h; 
  t.trim();

  if (t.length() != 5 || t.charAt(2) != ':') return -1;

  int hh = t.substring(0, 2).toInt();
  int mm = t.substring(3, 5).toInt();
  if (hh < 0 || hh > 23 || mm < 0 || mm > 59) return -1;

  return hh * 60 + mm;
}

// ===== VERIFICA SE CHEGOU A HORA DE ALIMENTAR =====
void checarHorarios() {
  if (!estadoBotao) return;

  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("getLocalTime() falhou — sem hora NTP.");
    return;
  }

  int minutosAtuais = timeinfo.tm_hour * 60 + timeinfo.tm_min;
  int diaDoAno = timeinfo.tm_yday; // 0..365
  Serial.printf("Hora atual: %02d:%02d  (%d min), diaDoAno: %d\n", 
                timeinfo.tm_hour, timeinfo.tm_min, minutosAtuais, diaDoAno);

  for (int i = 0; i < 3; i++) {
    int minutosConfig = strToMinutes(horarios[i]);
    if (minutosConfig < 0) continue; // se horário inválido, ignora
    Serial.printf("  Verificando Horario[%d] = %s (%d)\n", i, horarios[i].c_str(), minutosConfig);

    // executa se for a hora certa e ainda não tiver rodado nesse dia
    if (abs(minutosAtuais - minutosConfig) <= 1 && lastRunDay[i] != diaDoAno) {
      Serial.println("  -> MATCH! executando alimentar()");
      alimentar();
      lastRunDay[i] = diaDoAno;  
      break; 
    }
  }
}

// ===== CONFIGURAÇÃO INICIAL =====
void setup() {
  Serial.begin(115200);

  // conecta ao Wi-Fi usando WiFiManager
  WiFiManager wm;
  bool res = wm.autoConnect("PetFeeder_Config");
  if (!res) {
    Serial.println("WiFiManager falhou, reiniciando...");
    ESP.restart();
  }
  Serial.println("Wi-Fi conectado.");

  // configura fuso horário (-3h) e servidores de hora
  configTime(-3 * 3600, 0, "pool.ntp.org", "time.nist.gov");

  // tenta obter a hora atual do servidor NTP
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

  // conecta ao servidor do Blynk
  Blynk.config(BLYNK_AUTH_TOKEN);
  Blynk.connect();

  // configura o motor de passo
  motor.setMaxSpeed(8000);       // velocidade máxima
  motor.setAcceleration(3000);   // aceleração
  motor.setEnablePin(EN_PIN);
  motor.setPinsInverted(false, true, true); 
  motor.disableOutputs(); 

  // agenda a função que verifica horários a cada 15 segundos
  timer.setInterval(15000L, checarHorarios);

  Serial.println("Setup concluído.");
}

// ===== LOOP PRINCIPAL =====
void loop() {
  Blynk.run();  // mantém a comunicação com o app Blynk
  timer.run();  // executa tarefas programadas
}