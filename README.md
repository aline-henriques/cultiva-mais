# CULTIVA+ — Irrigação automática com ESP32

O sistema mede a umidade do solo a cada 1 segundo. Quando ela fica abaixo de **45%**, o relé liga a bomba d'água, que desliga sozinha assim que a umidade volta a ficar acima desse limite.

## Conteúdo da pasta

| Arquivo | Descrição |
| --- | --- |
| `CULTIVA_MAIS.ino` | Código-fonte (Arduino IDE / ESP32) |
| `README.md` | Este documento |

## Componentes

- ESP32 clássico (ex.: ESP32-WROOM-32 DevKit)
- Sensor de umidade do solo resistivo (sonda + módulo LM393), usando a saída analógica AO
- Módulo relé compatível com lógica de 3,3 V
- Bomba d'água com fonte própria
- Jumpers e protoboard

## Ligações

| Componente | Pino do componente | ESP32 |
| --- | --- | --- |
| Sensor de umidade | AO | GPIO34 |
| Sensor de umidade | VCC | GPIO25 (energizado só durante a leitura) |
| Sensor de umidade | GND | GND |
| Relé | IN | GPIO26 |
| Relé | VCC / GND | 3V3 ou 5V (conforme o módulo) / GND |
| Bomba | — | Contatos COM e NO do relé, com fonte própria |

> O sensor só é energizado durante a leitura, o que reduz a corrosão da sonda. Antes de alimentá-lo direto pelo GPIO25, confira se o consumo do módulo é compatível com o pino.

## Como funciona

1. **Leitura:** o ESP32 liga o sensor, espera 25 ms, descarta a primeira conversão e faz 9 leituras. A mediana delas é usada para filtrar ruído.
2. **Conversão em %:** a leitura é convertida numa escala linear entre os pontos calibrados de seco (0%) e úmido (100%), com resolução de 0,1%.
3. **Controle:** se a umidade estiver abaixo de 45%, a bomba liga. Caso contrário, fica desligada.
4. **Segurança:**
   - A bomba fica desligada enquanto o sistema não estiver calibrado ou se houver falha na memória.
   - O relé já inicia no nível desligado, para evitar acionamento no boot.
   - A calibração é rejeitada se os pontos de seco e úmido ficarem muito próximos (menos de 100 de diferença no ADC).
5. **Memória:** a calibração fica salva na memória flash (biblioteca Preferences) e continua lá depois que a placa é reiniciada.

## Como usar

1. Abra `CULTIVA_MAIS.ino` na Arduino IDE com o pacote de placas **esp32** instalado.
2. Selecione a placa (ex.: *ESP32 Dev Module*) e a porta, e faça o upload.
3. Abra o Monitor Serial em **115200 baud**.
4. Calibre o sensor:
   - Com a sonda no solo **seco** (ou no ar), envie `0`. A placa salva o 0% e reinicia.
   - Com a sonda no solo **encharcado** (ou na água), envie `100`. A placa salva o 100%.
   - Para ver a calibração atual, envie `?`.
5. Coloque a sonda no vaso. A cada segundo, o Monitor Serial mostra o valor do ADC, a umidade e o estado da bomba.

## Configurações no código

| Constante | Padrão | Função |
| --- | --- | --- |
| `LIMITE_UMIDADE` | 45 | % abaixo da qual a bomba liga |
| `PERIODO_LEITURA_MS` | 1000 | Intervalo entre leituras (ms) |
| `RELE_ATIVO_EM_LOW` | false | Use `true` se o relé aciona com LOW |
| `NUM_AMOSTRAS` | 9 | Leituras por medição (mediana) |
