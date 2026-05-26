#include <stdint.h>
#include <MKL25Z4.h>

/* =================================================================
 * Pinos e LEDs
 *
 * LED verde:    PTB19  (active low, canal verde do RGB integrado)
 * LED azul:     PTD1   (active low, canal azul  do RGB integrado)
 *
 * O LED RGB compartilha o anodo em 3,3 V, portanto cada catodo
 * acende em nivel baixo (PCOR) e apaga em nivel alto (PSOR).
 * ================================================================= */
#define LED_VERDE_PIN          19U
#define LED_AZUL_PIN           1U

#define LED_VERDE_MASK         (1U << LED_VERDE_PIN)
#define LED_AZUL_MASK          (1U << LED_AZUL_PIN)

/* =================================================================
 * Estrategia de aquisicao sem hardware externo
 *
 * Sem fio jumper disponivel para variar a tensao em um pino externo
 * (como A0 = PTB0 = SE8), o programa alterna entre dois canais
 * INTERNOS do ADC0 que medem as proprias tensoes de referencia do
 * conversor (KL25 Sub-Family Reference Manual, capitulo 28):
 *
 *   SE29 = VREFSH  (referencia alta interna, ~3,3 V)
 *   SE30 = VREFSL  (referencia baixa interna, ~0 V)
 *
 * O comportamento esperado e LED verde aceso por 2 s (canal SE30,
 * leitura ~0), depois LED azul aceso por 2 s (canal SE29, leitura
 * ~4080), alternando indefinidamente. Essa estrategia demonstra o
 * mesmo principio do exercicio (aquisicao analogica + decisao por
 * faixa) sem depender de hardware externo.
 *
 * Para reverter para o teste com jumper em A0 quando o hardware
 * estiver disponivel, basta usar canais[0] = canais[1] = 8 (SE8) e
 * adicionar a configuracao PORTB->PCR[0] = PORT_PCR_MUX(0).
 * ================================================================= */
#define ADC_CH_VREFH           29U     /* referencia alta interna */
#define ADC_CH_VREFL           30U     /* referencia baixa interna */

/* =================================================================
 * Limiares de classificacao (12 bits, VREFH = 3,3 V)
 *
 *   > LIMIAR_ALTO  (~2,82 V): proximo de 3,3 V  -> acende LED azul
 *   < LIMIAR_BAIXO (~0,40 V): proximo de 0 V    -> acende LED verde
 *   zona intermediaria: ambos apagados
 * ================================================================= */
#define LIMIAR_ALTO            3500U
#define LIMIAR_BAIXO           500U

#define PERIODO_MS             2000U   /* tempo em cada canal */

/* Prototipos */
static uint16_t le_canal(uint8_t canal);
static void delayMs(int n);

int main(void)
{
        /* === (a) Habilita clocks === */
        SIM->SCGC5 |= SIM_SCGC5_PORTB_MASK | SIM_SCGC5_PORTD_MASK;
        SIM->SCGC6 |= SIM_SCGC6_ADC0_MASK;

        /* === (b) LED verde (PTB19) como saida, apagado === */
        PORTB->PCR[LED_VERDE_PIN] = PORT_PCR_MUX(1);
        GPIOB->PDDR |= LED_VERDE_MASK;
        GPIOB->PSOR  = LED_VERDE_MASK;

        /* === (c) LED azul (PTD1) como saida, apagado === */
        PORTD->PCR[LED_AZUL_PIN] = PORT_PCR_MUX(1);
        GPIOD->PDDR |= LED_AZUL_MASK;
        GPIOD->PSOR  = LED_AZUL_MASK;

        /* === (d) ADC0 ===
         * CFG1: ADLSMP = 1 (long sample), MODE = 01 (12 bits),
         *       ADICLK = 00 (bus clock), ADIV = 00 (/1).
         * SC2:  ADTRG = 0 (trigger por software), DMAEN = 0.
         * SC3:  conversao unica, sem media em hardware.
         *
         * Nota: canais internos SE26..SE30 nao precisam de
         * configuracao em PORT_PCR, pois nao estao ligados a pinos
         * externos. O multiplexador de entrada do proprio ADC e
         * quem seleciona a fonte interna.
         */
        ADC0->CFG1 = ADC_CFG1_ADLSMP_MASK | ADC_CFG1_MODE(1);
        ADC0->CFG2 = 0;
        ADC0->SC2  = 0;
        ADC0->SC3  = 0;

        /* Sequencia de canais a alternar */
        const uint8_t canais[2] = { ADC_CH_VREFL, ADC_CH_VREFH };
        uint8_t indice = 0;

        while (1) {
                /* (1) Le o canal atual */
                uint16_t valor = le_canal(canais[indice]);

                /* (2) Apaga ambos antes de decidir */
                GPIOB->PSOR = LED_VERDE_MASK;
                GPIOD->PSOR = LED_AZUL_MASK;

                /* (3) Decide qual LED acender pela faixa */
                if (valor > LIMIAR_ALTO) {
                        GPIOD->PCOR = LED_AZUL_MASK;   /* ~3,3 V */
                } else if (valor < LIMIAR_BAIXO) {
                        GPIOB->PCOR = LED_VERDE_MASK;  /* ~0 V   */
                }

                /* (4) Aguarda antes de alternar */
                delayMs(PERIODO_MS);

                /* (5) Alterna entre 0 e 1 */
                indice ^= 1U;
        }

        return 0;
}

/* =================================================================
 * le_canal: dispara uma conversao no canal indicado, espera o flag
 * COCO subir por polling e devolve o resultado de 12 bits.
 * ================================================================= */
static uint16_t le_canal(uint8_t canal)
{
        ADC0->SC1[0] = ADC_SC1_ADCH(canal);

        while (!(ADC0->SC1[0] & ADC_SC1_COCO_MASK)) {
                /* polling */
        }

        return (uint16_t)ADC0->R[0];
}

/* =================================================================
 * delayMs: bloqueio por loop calibrado (reaproveitado da atividade
 * 3). Bus clock do Zephyr 4.2 no KL25Z = 48 MHz; com variaveis
 * volatile, 4060 iteracoes do laco interno produzem cerca de 1 ms.
 * ================================================================= */
static void delayMs(int n)
{
        volatile int i;
        volatile int j;

        for (i = 0; i < n; i++) {
                for (j = 0; j < 4060; j++) {
                        /* corpo vazio */
                }
        }
}