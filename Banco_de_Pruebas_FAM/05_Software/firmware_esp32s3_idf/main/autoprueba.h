/*
 * Autoprueba de la API (solo variante de simulador, BANCO_AUTOPRUEBA).
 *
 * Una tarea hace peticiones HTTP al propio servidor y verifica las
 * respuestas. Cuando necesita otro peso en una celda imprime
 * "AP> PESO cN X" y espera; el escenario de Wokwi
 * (test/escenario_autoprueba.yaml) reacciona moviendo esa HX711.
 * Al final imprime "AUTOPRUEBA RESULTADO: ..." y "AUTOPRUEBA FIN".
 */
#pragma once

void autoprueba_iniciar(void);
