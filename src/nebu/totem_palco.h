#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------------------
// Totem de PALCO: sem máquina de estados e, por ora, sem programação para
// mostrar — ninguém empurra shows ainda (ver totem_palco.cpp). O que sobra é
// ceder a tela para os avisos do organizador, como os outros totens fazem.
// ---------------------------------------------------------------------------

void totemPalcoBegin();
void totemPalcoLoop();
