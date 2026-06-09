/* mutualExclusion.c - Demonstração de Exclusão Mútua com pthreads
 *
 * Estendido a partir do original de Joel Adams, Calvin College, Fall 2013.
 *
 * Extensões implementadas:
 *   - 5 contas bancárias com mutex individual por conta
 *   - 4 operações: depósito, saque, consulta de saldo, transferência
 *   - Seleção aleatória de operação e conta(s) por thread
 *   - Log (extrato) em arquivo por conta (pasta "extratos/")
 *   - Restrição de saldo insuficiente em saque e transferência
 *
 * Uso: ./mutualExclusion [numThreads]
 */

/* Necessário para rand_r() em modo -std=c99 */
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

#include "bankAccount.h"   /* estruturas e operações bancárias */

/* ─── Configurações da Simulação ────────────────────────────── */
#define NUM_TRANSACOES  200    /* transações por thread           */
#define VALOR_MAX       200.0  /* valor máximo por operação (R$)  */

/* ─── Tipos de Operação ─────────────────────────────────────── */
typedef enum {
    OP_DEPOSITO      = 0,
    OP_SAQUE         = 1,
    OP_CONSULTA      = 2,
    OP_TRANSFERENCIA = 3,
    NUM_OPERACOES    = 4
} Operacao;

/* ─── Argumento passado para cada thread ────────────────────── */
typedef struct {
    unsigned long id;       /* identificador da thread            */
    unsigned int  semente;  /* semente rand_r() — única por thread */
} ArgThread;

/* ─── Rotina da Thread ──────────────────────────────────────── */
void *rotina_thread(void *arg) {
    ArgThread *a = (ArgThread *) arg;
    unsigned int s = a->semente;
    int t;

    for (t = 0; t < NUM_TRANSACOES; t++) {

        /* Seleciona operação e conta de forma aleatória */
        Operacao op    = (Operacao)(rand_r(&s) % NUM_OPERACOES);
        int      conta = rand_r(&s) % NUM_ACCOUNTS;
        double   valor = ((rand_r(&s) % (int)(VALOR_MAX * 100)) + 1) / 100.0;

        switch (op) {

            case OP_DEPOSITO:
                depositar(conta, valor);
                break;

            case OP_SAQUE:
                sacar(conta, valor);
                break;

            case OP_CONSULTA:
                consultar_saldo(conta);
                break;

            case OP_TRANSFERENCIA: {
                /* Escolhe conta de destino diferente da origem */
                int destino = rand_r(&s) % (NUM_ACCOUNTS - 1);
                if (destino >= conta) destino++; /* pula a própria conta */
                transferir(conta, destino, valor);
                break;
            }

            default:
                break;
        }
    }

    free(arg);
    return NULL;
}

/* ─── Processamento da Linha de Comando ─────────────────────── */
unsigned long processar_args(int argc, char **argv) {
    if (argc == 2) {
        unsigned long n = strtoul(argv[1], NULL, 10);
        if (n < 1) {
            fprintf(stderr, "Numero de threads deve ser >= 1.\n");
            exit(1);
        }
        return n;
    } else if (argc == 1) {
        return 4;   /* padrão: 4 threads */
    } else {
        fprintf(stderr, "Uso: ./mutualExclusion [numThreads]\n");
        exit(1);
    }
}

/* ─── Main ──────────────────────────────────────────────────── */
int main(int argc, char **argv) {
    int i;
    unsigned long numThreads = processar_args(argc, argv);

    /* Inicializa banco (contas + logs) */
    inicializar_banco();

    printf("\n");
    printf("=======================================================\n");
    printf("  Sistema Bancario Multithreaded com Exclusao Mutua\n");
    printf("=======================================================\n");
    printf("  Contas:        %d\n",     NUM_ACCOUNTS);
    printf("  Threads:       %lu\n",    numThreads);
    printf("  Trans./thread: %d\n",     NUM_TRANSACOES);
    printf("  Saldo inicial: R$ %.2f por conta\n", SALDO_INICIAL);
    printf("=======================================================\n\n");

    /* Aloca array de handles */
    pthread_t *filhos = malloc(numThreads * sizeof(pthread_t));
    if (!filhos) { perror("malloc"); exit(1); }

    /* FORK: cria threads */
    for (i = 0; i < (int)numThreads; i++) {
        ArgThread *arg = malloc(sizeof(ArgThread));
        if (!arg) { perror("malloc"); exit(1); }
        arg->id      = (unsigned long)(i + 1);
        /* Semente única por thread: XOR de tempo e índice */
        arg->semente = (unsigned int)(time(NULL) ^ ((unsigned long)i * 2654435761UL));

        if (pthread_create(&filhos[i], NULL, rotina_thread, arg) != 0) {
            perror("pthread_create");
            exit(1);
        }
    }

    /* JOIN: aguarda todas as threads */
    for (i = 0; i < (int)numThreads; i++) {
        pthread_join(filhos[i], NULL);
    }

    /* Exibe saldo final de cada conta */
    printf("=======================================================\n");
    printf("  SALDOS FINAIS\n");
    printf("=======================================================\n");
    double total = 0.0;
    for (i = 0; i < NUM_ACCOUNTS; i++) {
        printf("  Conta %d: R$ %10.2f\n", contas[i].id, contas[i].saldo);
        total += contas[i].saldo;
    }
    printf("-------------------------------------------------------\n");
    printf("  Total geral: R$ %.2f\n", total);
    printf("  (Transferencias nao alteram o total; diferencas\n");
    printf("   resultam de saques aprovados e recusados.)\n");
    printf("=======================================================\n");
    printf("  Extratos salvos em: ./%s/extrato_contaN.txt\n", LOG_DIR);
    printf("=======================================================\n\n");

    /* Finaliza banco (fecha logs + destrói mutexes) */
    finalizar_banco();

    free(filhos);
    return 0;
}
