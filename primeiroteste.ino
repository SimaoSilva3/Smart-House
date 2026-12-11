#include <Wire.h>
#include <LiquidCrystal_I2C.h>

#define DEBUG_STATUS true

// Pinos na ESP32-C6-DevKitM-1
const int PIN_CHAMA  = 0;   // Lado esquerdo: pino 0
const int PIN_MQ2    = 1;   // Lado esquerdo: pino 1
const int PIN_SDA    = 6;   // Lado esquerdo: pino 6
const int PIN_SCL    = 7;   // Lado esquerdo: pino 7
const int PIN_BUZZER = 18;  // Lado direito:  pino 18
const int PIN_RELE   = 19;  // Lado direito:  pino 19 (reservado para o rele)

// Limiares de disparo
const int MARGEM_CHAMA = 500;
const int LIMIAR_GAS   = 1500;

int valorBaseChama = 0;

// Usa o mesmo endereco (0x27 ou 0x3F) do teu modulo I2C
LiquidCrystal_I2C lcd(0x27, 16, 2);

bool verificarI2C(byte endereco) {
  Wire.beginTransmission(endereco);
  return (Wire.endTransmission() == 0);
}

void setup() {
  Serial.begin(115200);
  delay(800);

  if (DEBUG_STATUS) {
    Serial.println("\n=================================================");
    Serial.println("   AUTODIAGNOSTICO DO SISTEMA (ESP32-C6-DevKitM) ");
    Serial.println("=================================================");
  }

  // 1. Teste rapido ao Buzzer
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  if (DEBUG_STATUS) Serial.print("[1/4] Teste Buzzer (GPIO 18)... ");
  tone(PIN_BUZZER, 2000);
  delay(150);
  noTone(PIN_BUZZER);
  if (DEBUG_STATUS) Serial.println("OK (pulso enviado)");

  // 2. Inicializacao do LCD nos pinos 6 e 7
  Wire.begin(PIN_SDA, PIN_SCL);
  lcd.init();
  Wire.begin(PIN_SDA, PIN_SCL); // Garante que os pinos 6 e 7 se mantem ativos na C6
  lcd.backlight();

  if (DEBUG_STATUS) {
    Serial.print("[2/4] Verificando LCD I2C (SDA=6, SCL=7)... ");
    if (verificarI2C(0x27)) {
      Serial.println("OK (encontrado em 0x27)");
    } else if (verificarI2C(0x3F)) {
      Serial.println("AVISO: encontrado em 0x3F (altera 0x27 para 0x3F no codigo!)");
    } else {
      Serial.println("ERRO: nenhum LCD detetado! Verifica fios SDA=6 e SCL=7.");
    }
  }

  // 3. Calibracao automatica do Sensor de Chama V2
  lcd.setCursor(0, 0);
  lcd.print("Debug: Calibrar");
  lcd.setCursor(0, 1);
  lcd.print("Sem chama perto");

  if (DEBUG_STATUS) Serial.print("[3/4] Calibrando Sensor Chama (GPIO 0)... ");

  long soma = 0;
  for (int i = 0; i < 20; i++) {
    soma += analogRead(PIN_CHAMA);
    delay(50);
  }
  valorBaseChama = soma / 20;

  if (DEBUG_STATUS) {
    Serial.print("Base=");
    Serial.println(valorBaseChama);
  }

  // 4. Diagnostico inicial do MQ-2
  int mq2Inicial = analogRead(PIN_MQ2);
  if (DEBUG_STATUS) {
    Serial.print("[4/4] Leitura inicial MQ-2 (GPIO 1): ");
    Serial.println(mq2Inicial);
    Serial.println("=================================================\n");
  }

  delay(500);
  lcd.clear();
}

void loop() {
  int valorChama = analogRead(PIN_CHAMA);
  int valorGas   = analogRead(PIN_MQ2);

  int difChama = abs(valorChama - valorBaseChama);
  bool alertaChama = difChama > MARGEM_CHAMA;
  bool alertaGas   = valorGas > LIMIAR_GAS;

  String estadoSistema = "NORMAL";
  if (alertaChama && alertaGas) {
    estadoSistema = "CRITICO (FOGO+GAS)";
  } else if (alertaChama) {
    estadoSistema = "ALERTA FOGO";
  } else if (alertaGas) {
    estadoSistema = "ALERTA GAS";
  }

  bool buzzerAtivo = false;
  if (alertaChama || alertaGas) {
    if ((millis() / 500) % 2 == 0) {
      tone(PIN_BUZZER, 2000);
      buzzerAtivo = true;
    } else {
      noTone(PIN_BUZZER);
      buzzerAtivo = false;
    }
  } else {
    noTone(PIN_BUZZER);
    digitalWrite(PIN_BUZZER, LOW);
    buzzerAtivo = false;
  }

  if (DEBUG_STATUS) {
    Serial.print("[");
    Serial.print(millis() / 1000.0, 1);
    Serial.print("s] STATUS: ");
    Serial.print(estadoSistema);
    Serial.print(" | MQ2: ");
    Serial.print(valorGas);
    Serial.print(" | CHAMA: ");
    Serial.print(valorChama);
    Serial.print(" (Base:");
    Serial.print(valorBaseChama);
    Serial.print(") | BUZZER: ");
    Serial.println(buzzerAtivo ? "ON" : "OFF");
  }

  lcd.setCursor(0, 0);
  lcd.print("G:");
  lcd.print(valorGas);
  lcd.print(" C:");
  lcd.print(valorChama);
  lcd.print("    ");

  lcd.setCursor(0, 1);
  if (alertaChama && alertaGas) {
    lcd.print("ALERTA:FOGO+GAS!");
  } else if (alertaChama) {
    lcd.print("ALERTA: FOGO!   ");
  } else if (alertaGas) {
    lcd.print("ALERTA: GAS/FUMO");
  } else {
    lcd.print("Estado: Normal  ");
  }

  delay(200);
}
