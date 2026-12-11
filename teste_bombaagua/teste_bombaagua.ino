// --- PINOS DO TESTE: CHAMA -> RELÉ -> BOMBA ---
const int PIN_CHAMA = 0;   // Sensor de chama (GPIO00)
const int PIN_RELE  = 19;  // Módulo Relé IN1 (GPIO19)

// Módulo relé vermelho: ativa com HIGH (acende o 2.º LED ao detetar chama)
#define RELE_ATIVO   HIGH
#define RELE_INATIVO LOW

// Em repouso lê ~60-100; acima de 500 aciona o relé e a bomba
const int LIMIAR_CHAMA = 500;

// Tempo mínimo que a bomba fica ligada após detetar chama (ms)
const unsigned long TEMPO_BOMBA_MS = 2000;

bool bombaLigada = false;
unsigned long ultimoMomentoChama = 0;
unsigned long ultimoPrint = 0;

void setup() {
  Serial.begin(115200);
  delay(800);

  pinMode(PIN_RELE, OUTPUT);
  digitalWrite(PIN_RELE, RELE_INATIVO); // Garante relé desligado no arranque

  Serial.println("\n=== TESTE: SENSOR DE CHAMA -> RELE -> BOMBA ===");
  Serial.println("Aproxime um isqueiro do sensor para acionar a bomba.\n");
}

void loop() {
  int leituraChama = analogRead(PIN_CHAMA);
  bool chamaDetetada = (leituraChama > LIMIAR_CHAMA);

  if (chamaDetetada) {
    ultimoMomentoChama = millis();

    if (!bombaLigada) {
      bombaLigada = true;
      digitalWrite(PIN_RELE, RELE_ATIVO);
      Serial.print("[ALERTA] Chama detetada (valor: ");
      Serial.print(leituraChama);
      Serial.println(") -> RELE E BOMBA LIGADOS!");
    }
  } else {
    if (bombaLigada && (millis() - ultimoMomentoChama >= TEMPO_BOMBA_MS)) {
      bombaLigada = false;
      digitalWrite(PIN_RELE, RELE_INATIVO);
      Serial.println("[OK] Chama apagada -> RELE E BOMBA DESLIGADOS.");
    }
  }

  if (millis() - ultimoPrint >= 400) {
    ultimoPrint = millis();
    Serial.print("Leitura Chama: ");
    Serial.print(leituraChama);
    Serial.print(" | Estado Bomba: ");
    Serial.println(bombaLigada ? "LIGADA" : "DESLIGADA");
  }

  delay(20);
}