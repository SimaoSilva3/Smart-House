#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// =====================================================================
// 1. CONFIGURAÇÃO WI-FI (Alterar para o vosso Hotspot ou Router 2.4 GHz)
// =====================================================================
const char* WIFI_SSID     = "NOME_DA_REDE_WIFI";
const char* WIFI_PASSWORD = "PASSWORD_DA_REDE";

// =====================================================================
// 2. DEFINIÇÃO DE PINOS (ESP32-C6-DevKitM-1)
// =====================================================================
const int PIN_CHAMA    = 0;   // Sensor de Chama (GPIO00 - 3,3 V)
const int PIN_GAS      = 1;   // Sensor MQ-2 via divisor 2x10k (GPIO01)
const int PIN_SDA      = 4;   // LCD 16x2 I2C SDA (GPIO04)
const int PIN_SCL      = 5;   // LCD 16x2 I2C SCL (GPIO05)
const int PIN_BUZZER   = 18;  // Buzzer Passivo + (GPIO18)
const int PIN_RELE     = 19;  // Módulo Relé IN1 -> Bomba (GPIO19)
const int PIN_LED_GAS  = 20;  // LED Vermelho 2: Alerta de Gás/Fumo (GPIO20)
const int PIN_LED_FOGO = 21;  // LED Vermelho 1: Alerta de Fogo (GPIO21)

// =====================================================================
// 3. CALIBRAÇÃO E TEMPOS
// =====================================================================
#define RELE_ATIVO   HIGH
#define RELE_INATIVO LOW

const int LIMIAR_CHAMA = 500;   // Repouso ~60-100 | Fogo > 500
const int LIMIAR_GAS   = 1800;  // Ar limpo ~300-1200 | Gás/Fumo > 1800

const unsigned long TEMPO_BOMBA_MS = 1000; // Bomba ligada 1s após fogo apagar

// =====================================================================
// 4. OBJETOS E VARIÁVEIS DE ESTADO
// =====================================================================
WebServer server(80);
LiquidCrystal_I2C lcd(0x27, 16, 2);
bool lcdDisponivel = false;

int leituraChamaAtual = 0;
int leituraGasAtual   = 0;
bool fogoDetetado     = false;
bool gasDetetado      = false;
bool bombaLigada      = false;

unsigned long ultimoMomentoFogo   = 0;
unsigned long ultimoUpdateLCD     = 0;
unsigned long ultimoUpdateSerial  = 0;
unsigned long ultimoToggleBuzzer  = 0;
unsigned long ultimaTentativaWiFi = 0;
bool estadoTomBuzzer = false;

// =====================================================================
// 5. PÁGINA WEB ALOJADA NO ESP32-C6 (HTML + CSS + JS)
// =====================================================================
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Smart House — Monitorização de Segurança</title>
  <style>
    :root {
      --bg: #0f172a;
      --card: #1e293b;
      --text: #f8fafc;
      --muted: #94a3b8;
      --ok: #10b981;
      --warn: #f59e0b;
      --danger: #ef4444;
    }
    * { box-sizing: border-box; margin: 0; padding: 0; font-family: system-ui, -apple-system, sans-serif; }
    body { background: var(--bg); color: var(--text); padding: 20px; display: flex; justify-content: center; }
    .container { width: 100%; max-width: 720px; }
    header { text-align: center; margin-bottom: 20px; }
    header h1 { font-size: 1.6rem; margin-bottom: 4px; }
    header p { color: var(--muted); font-size: 0.9rem; }

    .banner {
      padding: 18px; border-radius: 12px; text-align: center;
      font-weight: 700; font-size: 1.2rem; margin-bottom: 20px;
      background: rgba(16, 185, 129, 0.15); border: 2px solid var(--ok); color: #6ee7b7;
      transition: all 0.25s ease;
    }
    .banner.warn {
      background: rgba(245, 158, 11, 0.18); border-color: var(--warn); color: #fcd34d;
    }
    .banner.danger {
      background: rgba(239, 68, 68, 0.25); border-color: var(--danger); color: #fca5a5;
      animation: pulse 1s infinite;
    }
    @keyframes pulse { 0%, 100% { transform: scale(1); } 50% { transform: scale(1.015); } }

    .grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(280px, 1fr)); gap: 16px; }
    .card {
      background: var(--card); border-radius: 12px; padding: 20px;
      border: 1px solid #334155; transition: border-color 0.25s ease;
    }
    .card.alert-fire { border: 2px solid var(--danger); }
    .card.alert-gas  { border: 2px solid var(--warn); }

    .card-header { display: flex; justify-content: space-between; align-items: center; margin-bottom: 14px; }
    .card-title { font-size: 1.05rem; font-weight: 600; }
    .badge {
      padding: 4px 10px; border-radius: 999px; font-size: 0.78rem; font-weight: 700;
      background: rgba(16, 185, 129, 0.2); color: #6ee7b7;
    }
    .badge.fire { background: rgba(239, 68, 68, 0.25); color: #fca5a5; }
    .badge.gas  { background: rgba(245, 158, 11, 0.25); color: #fcd34d; }

    .value { font-size: 2.2rem; font-weight: 800; margin-bottom: 6px; }
    .sub { color: var(--muted); font-size: 0.85rem; }
    .pump-box {
      margin-top: 14px; padding-top: 12px; border-top: 1px solid #334155;
      display: flex; justify-content: space-between; font-size: 0.9rem;
    }
    footer { text-align: center; margin-top: 22px; color: var(--muted); font-size: 0.8rem; }
  </style>
</head>
<body>
  <div class="container">
    <header>
      <h1>Smart House — Segurança</h1>
      <p>Monitorização de Incêndio e Gás em Tempo Real</p>
    </header>

    <div id="banner" class="banner">SISTEMA SEGURO — SEM ALERTAS</div>

    <div class="grid">
      <div id="card-fogo" class="card">
        <div class="card-header">
          <span class="card-title">Sensor de Chama</span>
          <span id="badge-fogo" class="badge">NORMAL</span>
        </div>
        <div id="val-fogo" class="value">--</div>
        <div id="lim-fogo" class="sub">Limiar de disparo: > 500</div>
        <div class="pump-box">
          <span>Bomba de Água (Relé):</span>
          <strong id="estado-bomba" style="color:#94a3b8;">DESLIGADA</strong>
        </div>
      </div>

      <div id="card-gas" class="card">
        <div class="card-header">
          <span class="card-title">Sensor Gás / Fumo (MQ-2)</span>
          <span id="badge-gas" class="badge">AR LIMPO</span>
        </div>
        <div id="val-gas" class="value">--</div>
        <div id="lim-gas" class="sub">Limiar de disparo: > 1800</div>
        <div class="pump-box">
          <span>Ação Automática:</span>
          <strong id="acao-gas" style="color:#94a3b8;">Monitorização</strong>
        </div>
      </div>
    </div>

    <footer id="footer-status">A ligar ao ESP32-C6...</footer>
  </div>

  <script>
    async function atualizarDados() {
      try {
        const res = await fetch('/api/status');
        const d = await res.json();

        document.getElementById('val-fogo').textContent = d.chama;
        document.getElementById('val-gas').textContent = d.gas;
        document.getElementById('lim-fogo').textContent = 'Limiar de disparo: > ' + d.limiarChama;
        document.getElementById('lim-gas').textContent = 'Limiar de disparo: > ' + d.limiarGas;

        const banner = document.getElementById('banner');
        const cardFogo = document.getElementById('card-fogo');
        const cardGas = document.getElementById('card-gas');
        const badgeFogo = document.getElementById('badge-fogo');
        const badgeGas = document.getElementById('badge-gas');
        const bombaEl = document.getElementById('estado-bomba');
        const acaoGasEl = document.getElementById('acao-gas');

        // Banner principal
        if (d.fogo && d.gasAlerta) {
          banner.className = 'banner danger';
          banner.textContent = 'PERIGO CRÍTICO: FOGO E GÁS DETETADOS!';
        } else if (d.fogo) {
          banner.className = 'banner danger';
          banner.textContent = 'PERIGO: FOGO DETETADO — EXTINÇÃO ATIVA!';
        } else if (d.gasAlerta) {
          banner.className = 'banner warn';
          banner.textContent = 'ALERTA: FUGA DE GÁS OU FUMO DETETADO!';
        } else {
          banner.className = 'banner';
          banner.textContent = 'SISTEMA SEGURO — SEM ALERTAS';
        }

        // Cartão Chama + Bomba
        if (d.fogo) {
          cardFogo.className = 'card alert-fire';
          badgeFogo.className = 'badge fire';
          badgeFogo.textContent = 'FOGO DETETADO';
        } else {
          cardFogo.className = 'card';
          badgeFogo.className = 'badge';
          badgeFogo.textContent = 'NORMAL';
        }

        if (d.bomba) {
          bombaEl.textContent = 'LIGADA (A EXTINGUIR)';
          bombaEl.style.color = '#ef4444';
        } else {
          bombaEl.textContent = 'DESLIGADA';
          bombaEl.style.color = '#94a3b8';
        }

        // Cartão Gás
        if (d.gasAlerta) {
          cardGas.className = 'card alert-gas';
          badgeGas.className = 'badge gas';
          badgeGas.textContent = 'GÁS / FUMO';
          acaoGasEl.textContent = 'Alarme Sonoro + LED';
          acaoGasEl.style.color = '#f59e0b';
        } else {
          cardGas.className = 'card';
          badgeGas.className = 'badge';
          badgeGas.textContent = 'AR LIMPO';
          acaoGasEl.textContent = 'Monitorização';
          acaoGasEl.style.color = '#94a3b8';
        }

        const agora = new Date().toLocaleTimeString('pt-PT');
        document.getElementById('footer-status').textContent = 'Ligado ao ESP32-C6 • Última leitura: ' + agora;
      } catch (e) {
        document.getElementById('footer-status').textContent = 'Sem ligação ao ESP32-C6 — a tentar reconectar...';
      }
    }

    setInterval(atualizarDados, 600);
    atualizarDados();
  </script>
</body>
</html>
)rawliteral";

// =====================================================================
// 6. HANDLERS DO SERVIDOR WEB
// =====================================================================
void handleRoot() {
  server.send_P(200, "text/html", INDEX_HTML);
}

void handleStatus() {
  String json = "{";
  json += "\"chama\":" + String(leituraChamaAtual) + ",";
  json += "\"gas\":" + String(leituraGasAtual) + ",";
  json += "\"fogo\":" + String(fogoDetetado ? "true" : "false") + ",";
  json += "\"gasAlerta\":" + String(gasDetetado ? "true" : "false") + ",";
  json += "\"bomba\":" + String(bombaLigada ? "true" : "false") + ",";
  json += "\"limiarChama\":" + String(LIMIAR_CHAMA) + ",";
  json += "\"limiarGas\":" + String(LIMIAR_GAS);
  json += "}";
  server.send(200, "application/json", json);
}

// =====================================================================
// 7. FUNÇÕES AUXILIARES DOS SENSORES E ATUADORES
// =====================================================================
byte detetarEnderecoI2C() {
  byte enderecos[] = {0x27, 0x3F};
  for (byte addr : enderecos) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) return addr;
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

void atualizarLCD(int chama, int gas, bool fogo, bool gasAl) {
  if (!lcdDisponivel) return;

  char linha0[17];
  char linha1[17];

  snprintf(linha0, sizeof(linha0), "C:%-4d G:%-4d   ", chama, gas);

  if (fogo && gasAl) {
    snprintf(linha1, sizeof(linha1), "PERIGO:FOGO+GAS!");
  } else if (fogo) {
    snprintf(linha1, sizeof(linha1), "ALERTA: FOGO!   ");
  } else if (gasAl) {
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
// 8. SETUP
// =====================================================================
void setup() {
  Serial.begin(115200);
  delay(500);

  // Garantir todas as saídas desligadas no arranque
  pinMode(PIN_RELE, OUTPUT);
  digitalWrite(PIN_RELE, RELE_INATIVO);

  pinMode(PIN_LED_FOGO, OUTPUT);
  digitalWrite(PIN_LED_FOGO, LOW);

  pinMode(PIN_LED_GAS, OUTPUT);
  digitalWrite(PIN_LED_GAS, LOW);

  pinMode(PIN_BUZZER, OUTPUT);
  noTone(PIN_BUZZER);

  // Inicializar LCD 16x2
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
    lcd.print("A ligar Wi-Fi...");
  }

  // Ligar ao Wi-Fi (máx. 10 segundos no arranque para não atrasar a segurança)
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  WiFi.setSleep(false); // Evita atrasos na resposta da página web

  Serial.print("\nA ligar ao Wi-Fi: ");
  Serial.println(WIFI_SSID);

  int tentativas = 0;
  while (WiFi.status() != WL_CONNECTED && tentativas < 20) {
    delay(500);
    Serial.print(".");
    tentativas++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    String ipStr = WiFi.localIP().toString();
    Serial.println("\n[WI-FI OK] Aceda no browser a: http://" + ipStr);

    if (lcdDisponivel) {
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Wi-Fi Ligado!   ");
      lcd.setCursor(0, 1);
      lcd.print(ipStr);
      delay(3500); // Mostra o IP no LCD durante 3,5 s para facilitar o acesso
    }
  } else {
    Serial.println("\n[AVISO] Wi-Fi nao ligado agora. Sistema local ativo na mesma.");
    if (lcdDisponivel) {
      lcd.setCursor(0, 1);
      lcd.print("Modo Offline    ");
      delay(1500);
    }
  }

  // Iniciar Servidor Web
  server.on("/", handleRoot);
  server.on("/api/status", handleStatus);
  server.begin();
  Serial.println("=== SMART HOUSE: SISTEMA + SERVIDOR WEB ATIVOS ===");
}

// =====================================================================
// 9. LOOP PRINCIPAL
// =====================================================================
void loop() {
  // 1. Atender pedidos do browser (não-bloqueante)
  server.handleClient();

  // 2. Reconexão Wi-Fi automática em segundo plano (a cada 15 s se cair)
  if (WiFi.status() != WL_CONNECTED && (millis() - ultimaTentativaWiFi >= 15000)) {
    ultimaTentativaWiFi = millis();
    WiFi.reconnect();
  }

  // 3. Leitura dos sensores
  leituraChamaAtual = lerSensorMedia(PIN_CHAMA);
  leituraGasAtual   = lerSensorMedia(PIN_GAS);

  fogoDetetado = (leituraChamaAtual > LIMIAR_CHAMA);
  gasDetetado  = (leituraGasAtual   > LIMIAR_GAS);

  // 4. LEDs individuais
  digitalWrite(PIN_LED_FOGO, fogoDetetado ? HIGH : LOW);
  digitalWrite(PIN_LED_GAS,  gasDetetado  ? HIGH : LOW);

  // 5. Bomba de Água (APENAS em caso de FOGO, com retenção de 1 s)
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

  // 6. Buzzer Passivo
  atualizarBuzzer(fogoDetetado, gasDetetado);

  // 7. Atualizar LCD a cada 250 ms
  if (millis() - ultimoUpdateLCD >= 250) {
    ultimoUpdateLCD = millis();
    atualizarLCD(leituraChamaAtual, leituraGasAtual, fogoDetetado, gasDetetado);
  }

  // 8. Registo no Serial Monitor a cada 500 ms
  if (millis() - ultimoUpdateSerial >= 500) {
    ultimoUpdateSerial = millis();
    Serial.print("Chama: ");
    Serial.print(leituraChamaAtual);
    Serial.print(" | Gas: ");
    Serial.print(leituraGasAtual);
    Serial.print(" | Bomba: ");
    Serial.println(bombaLigada ? "LIGADA" : "DESLIGADA");
  }

  delay(5);
}