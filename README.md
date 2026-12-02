# IOT_ProjetoFinal.2026.2

**Sistema integrado de identificação, consumo, comunicação e pagamento para eventos utilizando Internet das Coisas (IoT).**

Projeto Final da disciplina de Internet das Coisas — 2026.2.

## 1. Contextualização

Em eventos com grande circulação de pessoas, atividades como o cadastro de participantes, a realização de pedidos, o controle de consumo e o pagamento podem gerar filas, dificuldades operacionais e problemas no gerenciamento de informações.

O projeto propõe o desenvolvimento de um sistema integrado de totens inteligentes, capaz de centralizar essas atividades por meio da identificação individual dos consumidores utilizando a tecnologia RFID (*Radio Frequency Identification*).

A solução integra sistemas embarcados, uma placa de circuito impresso desenvolvida especificamente para o projeto, comunicação MQTT, um servidor web desenvolvido em Flask, um banco de dados PostgreSQL e um sistema de pagamento via PIX.

Dessa forma, estabelece-se uma comunicação entre dispositivos físicos e aplicações digitais, aplicando os conceitos de Internet das Coisas a um cenário real de utilização.

## 2. Objetivos do projeto

O projeto tem como objetivo desenvolver uma infraestrutura que permita automatizar e centralizar o gerenciamento de consumidores durante um evento.

Entre seus principais objetivos, destacam-se:

- Identificar individualmente os participantes por meio da tecnologia RFID.
- Associar os dados cadastrais de cada consumidor a um identificador físico e a um endereço eletrônico individual.
- Disponibilizar um cardápio digital personalizado, acessível por QR Code.
- Registrar os pedidos e contabilizar o consumo individual.
- Possibilitar a realização de um pagamento consolidado ao final do evento.
- Permitir o envio centralizado de informações e avisos aos totens.
- Desenvolver uma PCB dedicada à integração dos componentes eletrônicos.
- Integrar dispositivos embarcados, serviços web e sistemas de gerenciamento de dados.

## 3. Funcionamento geral

Ao ingressar no evento, o participante realiza um cadastro contendo seus dados pessoais e recebe um identificador RFID. Durante esse processo, o servidor estabelece uma associação entre o CPF do consumidor, o UID da tag RFID e um link individual de acesso ao cardápio digital.

Ao longo do evento, o consumidor pode aproximar seu RFID de um dos totens de alimentação. O dispositivo realiza uma consulta ao servidor, identifica o participante e apresenta um QR Code correspondente ao seu cardápio.

Ao escanear o QR Code com seu celular, o consumidor é direcionado à interface web, na qual pode consultar os produtos disponíveis, selecionar suas quantidades e confirmar o pedido.

Os pedidos são registrados no banco de dados e associados ao respectivo consumidor, permitindo o cálculo do valor acumulado durante o evento.

Por fim, ao utilizar o totem de saída, o participante é novamente identificado pelo RFID. O sistema consulta o valor devido e solicita a geração de uma cobrança via PIX, apresentando o QR Code de pagamento no display do totem.

Após a confirmação do pagamento, o sistema realiza a baixa dos consumos associados ao participante.

### 3.1. Fluxo de utilização

1. Cadastro dos dados pessoais do consumidor.
2. Associação entre CPF, RFID e link individual.
3. Identificação do consumidor no totem de alimentação.
4. Exibição do QR Code de acesso ao cardápio.
5. Seleção e confirmação dos produtos pelo celular.
6. Registro dos pedidos no banco de dados.
7. Identificação do consumidor no totem de saída.
8. Consulta do valor acumulado.
9. Geração e apresentação do QR Code PIX.
10. Confirmação do pagamento e baixa do consumo.

## 4. Arquitetura do sistema

A arquitetura é composta por diferentes módulos que atuam de forma integrada, separando as responsabilidades de identificação, processamento, armazenamento, comunicação e apresentação das informações.

| Componente | Responsabilidade |
|---|---|
| ESP32-S3 | Processamento e controle dos totens físicos. |
| MFRC522 | Leitura dos identificadores RFID. |
| Display E-Paper WeAct 2,9″ | Apresentação de instruções, informações, avisos e QR Codes. |
| PCB dedicada | Integração elétrica e física dos componentes eletrônicos. |
| SPI | Comunicação local entre o microcontrolador e os periféricos. |
| MQTT | Comunicação entre dispositivos embarcados e serviços do sistema. |
| Flask | Processamento das requisições, regras de negócio e interfaces web. |
| PostgreSQL | Armazenamento e gerenciamento dos dados do sistema. |
| Node-RED | Integração e processamento do fluxo de pagamentos. |
| Grafana | Visualização e monitoramento de informações do sistema. |

### 4.1. Sistemas embarcados

Os totens utilizam microcontroladores ESP32-S3, responsáveis pela leitura dos dispositivos RFID, comunicação com o servidor e apresentação das informações ao usuário.

O firmware foi estruturado de maneira modular, permitindo que um mesmo dispositivo assuma diferentes funções conforme sua configuração inicial.

A comunicação local entre o microcontrolador, o leitor RFID e o display é realizada por meio do protocolo SPI, enquanto a comunicação entre os totens e os serviços externos ocorre por meio do protocolo MQTT.

Essa separação permite distinguir a comunicação interna do hardware da comunicação distribuída entre os dispositivos e o servidor.

### 4.2. Desenvolvimento da PCB

Com o objetivo de integrar os componentes eletrônicos dos totens, foi desenvolvida uma placa de circuito impresso (PCB — *Printed Circuit Board*) utilizando a plataforma EasyEDA.

A placa reúne as conexões entre o microcontrolador ESP32-S3, o leitor RFID MFRC522 e o display E-Paper WeAct de 2,9 polegadas.

Sua implementação busca reduzir a quantidade de conexões externas, organizar a distribuição dos sinais elétricos, facilitar a montagem dos dispositivos e aumentar a confiabilidade do sistema.

Além da integração física dos componentes, o desenvolvimento da placa envolveu desafios relacionados à comunicação SPI e à integridade dos sinais elétricos.

#### 4.2.1. Esquemático elétrico

O esquemático foi elaborado considerando o compartilhamento do barramento SPI (*Serial Peripheral Interface*) entre o leitor RFID e o display.

Embora ambos os periféricos utilizem sinais comuns de comunicação, cada dispositivo possui um sinal independente de seleção, permitindo que o ESP32 determine com qual componente deseja se comunicar.

<p align="center">
  <img src="docs/imagens/PCB_schematic.png" alt="Esquemático elétrico da PCB" width="850">
  <br>
  <em>Figura 1 — Esquemático elétrico desenvolvido no EasyEDA.</em>
</p>

| Sinal | GPIO | Dispositivo |
|---|---|---|
| SCK — Clock | GPIO 12 | RFID e display |
| MOSI — Transmissão de dados | GPIO 11 | RFID e display |
| MISO — Recepção de dados | GPIO 13 | RFID |
| CS/SS — Seleção do dispositivo | GPIO 10 | Display |
| SDA/SS — Seleção do dispositivo | GPIO 46 | RFID |
| RESET | GPIO 15 | Display |
| RESET | GPIO 17 | RFID |
| BUSY | GPIO 16 | Display |
| D/C — Dados ou comandos | GPIO 14 | Display |

> **Observação:** Os GPIOs 16 (BUSY) e 14 (D/C), responsáveis por sinais de controle do display E-Paper, não possuem conexões implementadas nas trilhas da PCB. Dessa forma, suas respectivas ligações entre o ESP32-S3 e o display serão realizadas externamente por meio de jumpers.

Nesse contexto, o pino identificado como SDA no módulo MFRC522 desempenha a função de seleção do dispositivo (SS/CS), uma vez que o módulo opera utilizando o protocolo SPI.

A utilização de um barramento compartilhado permite reduzir a quantidade de pinos ocupados no microcontrolador, mas exige um controle adequado dos sinais de seleção e das configurações de comunicação de cada periférico.

Os componentes utilizam alimentação de 3,3 V e uma referência de terra comum, conforme o esquemático desenvolvido.

#### 4.2.2. Desafios na comunicação SPI

Um dos principais desafios encontrados durante o desenvolvimento do hardware esteve relacionado à comunicação SPI, especialmente à integração do leitor RFID com o display E-Paper.

Por se tratar de um protocolo de comunicação síncrona, a transmissão e a interpretação dos dados dependem diretamente do sinal de clock (SCK), responsável por estabelecer os instantes nos quais os bits devem ser transmitidos e interpretados pelos dispositivos.

Dessa forma, perturbações nesse sinal podem comprometer a sincronização entre o microcontrolador e os periféricos.

Entre os principais fatores considerados durante o desenvolvimento da PCB, destacam-se:

- Interferência eletromagnética entre trilhas próximas.
- Acoplamento indesejado entre sinais digitais (*crosstalk*).
- Comprimento e posicionamento das trilhas.
- Reflexões e distorções dos sinais elétricos.
- Continuidade dos caminhos de retorno de corrente pelo GND.
- Controle dos sinais de seleção dos dispositivos conectados ao mesmo barramento.
- Compatibilidade entre as frequências e os modos de operação SPI utilizados pelos periféricos.

O compartilhamento do barramento exige que apenas o periférico selecionado participe da comunicação correspondente. Dessa forma, o controle incorreto dos sinais CS pode provocar conflitos de comunicação, independentemente da qualidade do roteamento da placa.

Já os problemas relacionados à integridade dos sinais podem ocasionar falhas intermitentes na leitura dos identificadores RFID, erros na transmissão de dados e dificuldades na atualização do display.

#### 4.2.3. Roteamento e distribuição das camadas

Para minimizar possíveis interferências, foi adotada uma PCB de duas camadas de cobre (*Top Layer* e *Bottom Layer*), permitindo uma distribuição mais adequada das conexões elétricas.

<p align="center">
  <img src="docs/imagens/PCB.png" alt="Layout e roteamento da PCB" width="600">
  <br>
  <em>Figura 2 — Layout e distribuição das trilhas da PCB desenvolvida no EasyEDA.</em>
</p>

Uma das estratégias de roteamento adotadas consiste em utilizar uma camada distinta para as trilhas responsáveis pela distribuição do sinal de clock, buscando reduzir sua proximidade e seu paralelismo com outras trilhas de comunicação.

Essa separação é particularmente relevante devido às rápidas transições de tensão presentes no sinal SCK, que podem produzir interferências em trilhas adjacentes por meio de acoplamentos capacitivos e indutivos.

Considerando que o sinal de clock é compartilhado entre o leitor RFID e o display, sua integridade é fundamental para o funcionamento de ambos os periféricos.

A distribuição das trilhas entre as duas camadas, associada à manutenção de uma referência de terra adequada, busca proporcionar:

- Redução do acoplamento entre sinais.
- Maior integridade do sinal de clock.
- Redução de possíveis interferências eletromagnéticas.
- Melhor organização das conexões elétricas.
- Maior estabilidade na comunicação entre os periféricos.
- Redução da quantidade de conexões externas.

A separação das trilhas entre camadas não constitui uma exigência do protocolo SPI, mas uma decisão de projeto voltada à melhoria da integridade dos sinais. Sua eficácia depende também da geometria das trilhas, da continuidade do plano de terra e dos caminhos de retorno das correntes.

O desenvolvimento da PCB representa, portanto, uma etapa importante na transição de um protótipo experimental para um dispositivo integrado, compacto e com maior potencial de confiabilidade operacional.

### 4.3. Comunicação MQTT

O protocolo MQTT é utilizado para estabelecer a comunicação entre os totens e os serviços responsáveis pelo processamento das informações.

Por meio de uma arquitetura baseada em publicação e assinatura de tópicos, os dispositivos conseguem solicitar informações ao servidor, transmitir identificadores RFID, receber respostas e apresentar avisos enviados pela organização.

Diferentemente do protocolo SPI, empregado na comunicação local entre os componentes eletrônicos, o MQTT permite a troca de informações entre dispositivos distribuídos e serviços conectados à rede.

Essa abordagem permite separar o processamento das informações da interação física com o consumidor, além de favorecer a expansão do sistema mediante a inclusão de novos totens.

### 4.4. Servidor web

O servidor, desenvolvido em Python com o framework Flask, constitui a principal camada de aplicação do sistema.

Suas responsabilidades incluem:

- Cadastro e gerenciamento dos consumidores.
- Associação entre RFID, CPF e link individual.
- Disponibilização do cardápio digital.
- Gerenciamento dos produtos.
- Processamento e registro dos pedidos.
- Consulta do valor acumulado por consumidor.
- Processamento das mensagens MQTT.
- Gerenciamento dos avisos enviados aos totens.
- Atualização dos registros de consumo após a confirmação do pagamento.

O servidor atua como intermediário entre os dispositivos físicos, as interfaces utilizadas pelos consumidores e o banco de dados.

### 4.5. Banco de dados

O PostgreSQL é utilizado para armazenar e relacionar as informações necessárias ao funcionamento do sistema.

A comunicação entre o servidor e o banco de dados é realizada por meio da biblioteca SQLAlchemy.

A centralização dessas informações permite que diferentes totens consultem os dados de um mesmo consumidor, independentemente do dispositivo utilizado para realizar o cadastro ou acessar o cardápio.

### 4.6. Pagamentos e monitoramento

O Node-RED é utilizado na integração do fluxo de pagamentos, intermediando as solicitações de cobrança e o retorno das informações necessárias à apresentação do QR Code PIX.

O repositório também disponibiliza uma configuração de dashboard para o Grafana, destinada à visualização de informações em uma sala de controle.

A integração dessas ferramentas permite estabelecer uma divisão entre o processamento das regras de negócio, a comunicação com os serviços de pagamento e a visualização das informações do evento.

## 5. Modalidades de totem

O firmware contempla quatro modalidades de operação, permitindo a distribuição dos dispositivos de acordo com as necessidades do evento.

A utilização de uma arquitetura de hardware compartilhada permite empregar os mesmos componentes eletrônicos para diferentes funcionalidades, alterando o comportamento do dispositivo por meio de sua configuração e do firmware.

### 5.1. Totem de entrada

Responsável pela identificação inicial e pelo auxílio ao cadastro dos participantes.

O dispositivo apresenta um QR Code de acesso à página de cadastro e realiza a leitura do identificador RFID, permitindo sua associação aos dados fornecidos pelo consumidor.

### 5.2. Totem de alimentação

Responsável por disponibilizar o acesso ao cardápio digital.

Ao realizar a leitura de um RFID, o dispositivo solicita ao servidor o nome e o link individual do consumidor. Em seguida, apresenta um QR Code que direciona o participante à interface de pedidos.

O processamento da compra ocorre no servidor web