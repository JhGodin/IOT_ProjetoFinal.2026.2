// Modelo de src/credenciais/credenciais.h (o de verdade esta no .gitignore).
//
// Copie este arquivo para src/credenciais/credenciais.h e preencha com os
// valores reais -- sem ele o firmware nao compila (equipe_mqtt.cpp inclui).
// Nao comite o arquivo preenchido.
//
// No Windows, pelo Prompt de Comando, dentro da pasta do projeto:
//   copy exemplos\credenciais.exemplo.h src\credenciais\credenciais.h

#pragma once

// Rede WiFi do local (a do evento/laboratorio, nao o AP que o totem levanta
// no boot -- esse e aberto e tem o nome gerado pelo MAC da placa).
const char WIFI_NOME[] = "";
const char WIFI_SENHA[] = "";

// Broker MQTT do projeto (mqtt.janks.dev.br:1883, fixo em equipe_mqtt.cpp).
// MQTT_CLIENTE_ID aqui e so historico: o firmware do totem monta o id dele a
// partir do papel escolhido no boot ("totem-entrada", "totem-saida", ...).
const char MQTT_CLIENTE_ID[] = "";
const char MQTT_USUARIO[] = "";
const char MQTT_SENHA[] = "";
