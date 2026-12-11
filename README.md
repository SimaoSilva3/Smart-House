# 🏠 Smart House — Sistema de Deteção e Extinção de Incêndios

Protótipo de segurança residencial desenvolvido com **ESP32-C6** para deteção automática de fogo, fumo e gases inflamáveis, equipado com alertas visuais/sonoros e sistema autónomo de extinção por água.

## ⚙️ Funcionalidades
- **Monitorização Contínua:** Leitura em tempo real de presença de chama (sensor IR) e concentração de gás/fumo (sensor **MQ-2**).
- **Extinção Automática:** Ativação de uma mini bomba de água submersível através de um módulo relé (com circuito de potência isolado) sempre que é detetada chama.
- **Alertas e Interface Local:** Sinalização sonora via buzzer passivo, alerta visual com LEDs indicadores e apresentação do estado do sistema num ecrã **LCD 16x2 (I2C)**.

## 🛠️ Hardware Utilizado
- **Microcontrolador:** ESP32-C6-DevKitM-1
- **Sensores:** Sensor de Chama (3 pinos) e Sensor de Gás/Fumo MQ-2 (com divisor de tensão de 2 × 10 kΩ)
- **Atuadores e Sinalização:** Módulo Relé 5V, Mini Bomba de Água Submersível (suporte de 4 pilhas AA), Buzzer Passivo, 2× LEDs Vermelhos e Display LCD 16x2 I2C
