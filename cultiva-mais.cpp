// CULTIVA+ | Irrigação automática, ESP32 
// GPIO34 <- AO do módulo (sinal de até 3,3 V); GND do módulo -> GND.
// GPIO25 -> habilitação da alimentação do sensor, ativa em HIGH.
// GPIO26 -> IN de um módulo de relé compatível com lógica de 3,3 V.
// A bomba usa fonte própria e os contatos COM e NO do relé.
// Monitor Serial, 115200 baud. Enviar um comando por vez:
//   0   mede o seco agora, salva o novo zero e reinicia a placa.
//   100 mede o úmido agora e salva a referência de 100%.
//   ?   mostra a calibração e os comandos.

#include <Arduino.h>
#include <Preferences.h>
#include <algorithm>
#include <driver/gpio.h>

constexpr uint8_t PINO_ALIMENTACAO = 25;
constexpr uint8_t PINO_SENSOR = 34;
constexpr uint8_t PINO_RELE = 26;
constexpr bool RELE_ATIVO_EM_LOW = false;
constexpr int LIMITE_UMIDADE = 45;
constexpr uint32_t PERIODO_LEITURA_MS = 1000;
constexpr int NUM_AMOSTRAS = 9;
constexpr int DISTANCIA_MINIMA_ADC = 100;
constexpr int SEM_REFERENCIA = 0xFFFF;

Preferences memoria;
bool memoriaDisponivel = false;
int seco = SEM_REFERENCIA;
int umido = SEM_REFERENCIA;
uint32_t ultimaLeitura = 0;

uint8_t nivelRele(bool ligar) {
  return (ligar != RELE_ATIVO_EM_LOW) ? HIGH : LOW;
}

void acionarBomba(bool ligar) {
  digitalWrite(PINO_RELE, nivelRele(ligar));
}

int medirSensor() {
  int amostras[NUM_AMOSTRAS];

  digitalWrite(PINO_ALIMENTACAO, HIGH);
  delay(25);
  analogRead(PINO_SENSOR);

  for (int i = 0; i < NUM_AMOSTRAS; ++i) {
    delay(4);
    amostras[i] = analogRead(PINO_SENSOR);
  }

  digitalWrite(PINO_ALIMENTACAO, LOW);
  std::sort(amostras, amostras + NUM_AMOSTRAS);
  return amostras[NUM_AMOSTRAS / 2];
}

void mostrarMenu() {
  Serial.println("Envie 0 = zerar e reiniciar | 100 = calibrar umido | ? = ajuda");

  Serial.print("ADC seco (0%): ");
  if (seco == SEM_REFERENCIA) Serial.println("pendente");
  else Serial.println(seco);

  Serial.print("ADC umido (100%): ");
  if (umido == SEM_REFERENCIA) Serial.println("pendente");
  else Serial.println(umido);
}

void carregarReferencias() {
  memoriaDisponivel = memoria.begin("cultivamais", false);
  if (!memoriaDisponivel) {
    Serial.println("Falha ao abrir memoria. Bomba desligada. Reinicie a placa e tente novamente.");
    return;
  }

  if (!memoria.isKey("pontos-v1")) return;

  const uint32_t pontos = memoria.getUInt("pontos-v1", UINT32_MAX);
  const int s = pontos >> 16;
  const int u = pontos & 0xFFFF;

  if ((s > 4095 && s != SEM_REFERENCIA) || (u > 4095 && u != SEM_REFERENCIA) ||
      (s != SEM_REFERENCIA && u != SEM_REFERENCIA && abs(u - s) < DISTANCIA_MINIMA_ADC)) {
    Serial.println("Referencias invalidas. Calibre novamente com 0 e 100.");
    return;
  }

  seco = s;
  umido = u;
}

void calibrar(bool definirZero) {
  acionarBomba(false);

  if (!memoriaDisponivel) {
    Serial.println("Falha de memoria. Reinicie a placa para tentar novamente.");
    return;
  }

  const int leitura = medirSensor();
  const int novoSeco = definirZero ? leitura : seco;
  const int novoUmido = definirZero ? umido : leitura;

  if (novoSeco != SEM_REFERENCIA && novoUmido != SEM_REFERENCIA &&
      abs(novoUmido - novoSeco) < DISTANCIA_MINIMA_ADC) {
    Serial.printf("ADC %d: pontos muito proximos. Calibracao anterior mantida. Confira o solo e AO.\n", leitura);
    return;
  }

  const uint32_t pontos = (uint32_t(novoSeco) << 16) | uint32_t(novoUmido);
  if (memoria.putUInt("pontos-v1", pontos) != sizeof(pontos)) {
    Serial.println("Falha ao salvar. Calibracao anterior mantida.");
    return;
  }

  seco = novoSeco;
  umido = novoUmido;
  Serial.printf("Referencia de %d%% salva: ADC %d.\n", definirZero ? 0 : 100, leitura);

  if (definirZero) {
    Serial.println("Reiniciando com o novo zero...");
    Serial.flush();
    ESP.restart();
  }
}

void atenderSerial() {
  if (!Serial.available()) return;

  String comando = Serial.readStringUntil('\n');
  comando.trim();
  if (comando.isEmpty()) return;

  if (comando == "0" || comando == "100") {
    calibrar(comando == "0");
    ultimaLeitura = millis();
  } else if (comando == "?") {
    mostrarMenu();
  } else {
    Serial.println("Comando desconhecido. Envie 0, 100 ou ?.");
  }
}

void atualizarIrrigacao() {
  const int leitura = medirSensor();

  if (seco == SEM_REFERENCIA || umido == SEM_REFERENCIA) {
    acionarBomba(false);
    Serial.printf("ADC %d | Bomba DESLIGADA | Falta calibrar%s%s.\n", leitura,
                  seco == SEM_REFERENCIA ? " 0%" : "", umido == SEM_REFERENCIA ? " 100%" : "");
    return;
  }

  const int decimos = constrain((leitura - seco) * 1000 / (umido - seco), 0, 1000);
  const bool ligar = decimos < LIMITE_UMIDADE * 10;

  acionarBomba(ligar);
  Serial.printf("ADC %d | Umidade %d,%d%% | Bomba %s\n", leitura,
                decimos / 10, decimos % 10, ligar ? "LIGADA" : "DESLIGADA");
}

void setup() {
  gpio_set_level(static_cast<gpio_num_t>(PINO_RELE), nivelRele(false));
  pinMode(PINO_RELE, OUTPUT);
  acionarBomba(false);

  pinMode(PINO_ALIMENTACAO, OUTPUT);
  digitalWrite(PINO_ALIMENTACAO, LOW);
  pinMode(PINO_SENSOR, INPUT);

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  Serial.begin(115200);
  Serial.setTimeout(80);
  Serial.printf("\nCULTIVA+ | Bomba liga abaixo de %d%%\n", LIMITE_UMIDADE);

  carregarReferencias();
  mostrarMenu();
  ultimaLeitura = millis() - PERIODO_LEITURA_MS;
}

void loop() {
  atenderSerial();

  const uint32_t agora = millis();
  if (agora - ultimaLeitura >= PERIODO_LEITURA_MS) {
    ultimaLeitura = agora;
    atualizarIrrigacao();
  }

  delay(1);
}
