#include <Wire.h>
#include <LiquidCrystal_I2C.h>


const int PIN_CHAMA    = 0;   // Sensor de Chama (GPIO00 - 3,3 V)
const int PIN_GAS      = 1;   // Sensor MQ-2 via divisor 2x10k (GPIO01)
const int PIN_SDA      = 4;   // LCD 16x2 I2C SDA (GPIO04)
const int PIN_SCL      = 5;   // LCD 16x2 I2C SCL (GPIO05)
const int PIN_BUZZER   = 18;  // Buzzer Passivo + (GPIO18)
const int PIN_RELE     = 19;  // Módulo Relé IN1 -> Bomba (GPIO19)
const int PIN_LED_GAS  = 20;  // LED Vermelho 2: Alerta de Gás/Fumo (GPIO20)
const int PIN_LED_FOGO = 21;  // LED Vermelho 1: Alerta de Fogo (GPIO21)

// =====================================================================
// 2. CALIBRAÇÃO E TEMPOS
// =====================================================================
// Relé vermelho validado: ativa com HIGH
#define RELE_ATIVO   HIGH
#define RELE_INATIVO LOW

// Limiares dos sensores
const int LIMIAR_CHAMA = 500;   // Repouso ~60-100 | Fogo > 500
const int LIMIAR_GAS   = 1800;  // Ar limpo ~300-1200 | Gás/Fumo > 1800

// Duração que a bomba permanece ligada após o fogo apagar (1 segundo)
const unsigned long TEMPO_BOMBA_MS = 1000;

// =====================================================================
// 3. OBJETOS E VARIÁVEIS DE CONTROLO
// =====================================================================
LiquidCrystal_I2C lcd(0x27, 16, 2);
bool lcdDisponivel = false;

bool bombaLigada = false;
unsigned long ultimoMomentoFogo = 0;

// Temporizadores não-bloqueantes
unsigned long ultimoUpdateLCD    = 0;
unsigned long ultimoUpdateSerial = 0;
unsigned long ultimoToggleBuzzer = 0;
bool estadoTomBuzzer = false;

// =====================================================================
// FUNÇÕES AUXILIARES
// =====================================================================
byte detetarEnderecoI2C() {
  byte enderecos[] = {0x27, 0x3F};
  for (byte addr : enderecos) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      return addr;
    }
  }
  return 0;
}

int lerSensorMedia(int pino) {
  long soma = 0;
  for (int i = 0; i < 4; i++) {
    soma += analogRead(pino);
  }
  return soma / 4;
}

void atualizarBuzzer(bool fogo, bool gas) {
  if (!fogo && !gas) {
    if (estadoTomBuzzer) {
      noTone(PIN_BUZZER);
      estadoTomBuzzer = false;
    }
    return;
  }

  // Fogo tem prioridade: beep rápido (150 ms) a 2500 Hz
  // Apenas Gás/Fumo: beep moderado (350 ms) a 1800 Hz
  unsigned long intervalo = fogo ? 150 : 350;
  int frequencia          = fogo ? 2500 : 1800;

  if (millis() - ultimoToggleBuzzer >= intervalo) {
    ultimoToggleBuzzer = millis();
    estadoTomBuzzer = !estadoTomBuzzer;
    if (estadoTomBuzzer) {
      tone(PIN_BUZZER, frequencia);
    } else {
      noTone(PIN_BUZZER);
    }
  }
}

void atualizarLCD(int chama, int gas, bool fogo, bool gasDetetado) {
  if (!lcdDisponivel) return;

  char linha0[17];
  char linha1[17];

  // Linha 0: valores em tempo real (16 caracteres exatos)
  snprintf(linha0, sizeof(linha0), "C:%-4d G:%-4d   ", chama, gas);

  // Linha 1: estado atual do sistema (16 caracteres exatos)
  if (fogo && gasDetetado) {
    snprintf(linha1, sizeof(linha1), "PERIGO:FOGO+GAS!");
  } else if (fogo) {
    snprintf(linha1, sizeof(linha1), "ALERTA: FOGO!   ");
  } else if (gasDetetado) {
    snprintf(linha1, sizeof(linha1), "ALERTA: GAS/FUMO");
  } else {
    snprintf(linha1, sizeof(linha1), "STATUS: NORMAL  ");
  }

  lcd.setCursor(0, 0);
  lcd.print(linha0);
  lcd.setCursor(0, 1);
  lcd.print(linha1);
}

// =====================================================================
// SETUP
// =====================================================================
void setup() {
  Serial.begin(115200);
  delay(500);

  // Configurar saídas e garantir tudo desligado no arranque
  pinMode(PIN_RELE, OUTPUT);
  digitalWrite(PIN_RELE, RELE_INATIVO);

  pinMode(PIN_LED_FOGO, OUTPUT);
  digitalWrite(PIN_LED_FOGO, LOW);

  pinMode(PIN_LED_GAS, OUTPUT);
  digitalWrite(PIN_LED_GAS, LOW);

  pinMode(PIN_BUZZER, OUTPUT);
  noTone(PIN_BUZZER);

  // Inicializar I2C e LCD 16x2
  Wire.begin(PIN_SDA, PIN_SCL);
  delay(200);
  byte enderecoLCD = detetarEnderecoI2C();
  if (enderecoLCD != 0) {
    lcd = LiquidCrystal_I2C(enderecoLCD, 16, 2);
    lcd.init();
    lcd.backlight();
    lcdDisponivel = true;

    lcd.setCursor(0, 0);
    lcd.print("  SMART HOUSE   ");
    lcd.setCursor(0, 1);
    lcd.print(" A INICIAR...   ");
    delay(1000);
  } else {
    Serial.println("[AVISO] LCD I2C nao detetado (verificar SDA=4, SCL=5 e 5V).");
  }

  Serial.println("\n=== SMART HOUSE: SISTEMA INTEGRADO ATIVO ===");
}

// =====================================================================
// LOOP PRINCIPAL
// =====================================================================
void loop() {
  // 1. Leitura dos sensores
  int leituraChama = lerSensorMedia(PIN_CHAMA);
  int leituraGas   = lerSensorMedia(PIN_GAS);

  bool fogoDetetado = (leituraChama > LIMIAR_CHAMA);
  bool gasDetetado  = (leituraGas   > LIMIAR_GAS);

  // 2. Controlo dos LEDs individuais
  digitalWrite(PIN_LED_FOGO, fogoDetetado ? HIGH : LOW);
  digitalWrite(PIN_LED_GAS,  gasDetetado  ? HIGH : LOW);

  // 3. Controlo da Bomba de Água (APENAS em caso de FOGO, com retenção de 1 s)
  if (fogoDetetado) {
    ultimoMomentoFogo = millis();
    if (!bombaLigada) {
      bombaLigada = true;
      digitalWrite(PIN_RELE, RELE_ATIVO);
      Serial.println("[BOMBA ON] Fogo detetado -> Bomba acionada!");
    }
  } else {
    if (bombaLigada && (millis() - ultimoMomentoFogo >= TEMPO_BOMBA_MS)) {
      bombaLigada = false;
      digitalWrite(PIN_RELE, RELE_INATIVO);
      Serial.println("[BOMBA OFF] Fogo extinto -> Bomba desligada apos 1s.");
    }
  }

  // 4. Controlo do Buzzer Passivo (Fogo ou Gás/Fumo)
  atualizarBuzzer(fogoDetetado, gasDetetado);

  // 5. Atualização do LCD a cada 250 ms (sem piscar)
  if (millis() - ultimoUpdateLCD >= 250) {
    ultimoUpdateLCD = millis();
    atualizarLCD(leituraChama, leituraGas, fogoDetetado, gasDetetado);
  }

  // 6. Registo no Serial Monitor a cada 500 ms
  if (millis() - ultimoUpdateSerial >= 500) {
    ultimoUpdateSerial = millis();
    Serial.print("Chama: ");
    Serial.print(leituraChama);
    Serial.print(" | Gas: ");
    Serial.print(leituraGas);
    Serial.print(" | LED Fogo: ");
    Serial.print(fogoDetetado ? "ON" : "OFF");
    Serial.print(" | LED Gas: ");
    Serial.print(gasDetetado ? "ON" : "OFF");
    Serial.print(" | Bomba: ");
    Serial.println(bombaLigada ? "LIGADA" : "DESLIGADA");
  }

  delay(10);
}