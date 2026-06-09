/* bankAccount.h - Simula um sistema bancário com múltiplas contas.
 *
 * Estendido a partir do original de Joel Adams, Calvin College, Fall 2013.
 *
 * Extensões:
 *   - 5 contas bancárias independentes
 *   - Mutex individual por conta (evita bloqueio desnecessário entre contas)
 *   - Mutex global para log em arquivo (evita entrelaçamento de escrita)
 *   - Operações: depósito, saque, consulta de saldo e transferência
 *   - Log (extrato) em arquivo por conta
 *   - Restrições: saque e transferência verificam saldo suficiente
 */

#ifndef BANK_ACCOUNT_H
#define BANK_ACCOUNT_H

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <time.h>

/* ─── Configurações ─────────────────────────────────────────── */
#define NUM_ACCOUNTS   5
#define SALDO_INICIAL  1000.00    /* saldo inicial de cada conta  */
#define LOG_DIR        "extratos" /* diretório dos arquivos de log */

/* ─── Estrutura de Conta ────────────────────────────────────── */
typedef struct {
    int             id;
    double          saldo;
    pthread_mutex_t lock;
} Conta;

/* ─── Variáveis Globais ─────────────────────────────────────── */
Conta           contas[NUM_ACCOUNTS];
pthread_mutex_t log_lock = PTHREAD_MUTEX_INITIALIZER; /* protege escrita nos logs */
FILE           *log_files[NUM_ACCOUNTS];              /* ponteiros de arquivo por conta */

/* ─── Funções Auxiliares ────────────────────────────────────── */

/* Retorna timestamp formatado.
   Chamada apenas dentro de regiões já protegidas pelo log_lock. */
static void timestamp(char *buf, size_t len) {
    time_t t = time(NULL);
    struct tm *tm_info = localtime(&t);
    strftime(buf, len, "%Y-%m-%d %H:%M:%S", tm_info);
}

/* Registra uma operação no log da conta indicada.
   DEVE ser chamado com o lock da conta JÁ ADQUIRIDO. */
static void log_operacao(int conta_id, const char *operacao,
                          double valor, double saldo_apos,
                          const char *obs) {
    char ts[32];
    timestamp(ts, sizeof(ts));

    pthread_mutex_lock(&log_lock);
    if (log_files[conta_id] != NULL) {
        fprintf(log_files[conta_id],
                "[%s] Conta %d | %-22s | Valor: %+10.2f | Saldo: %10.2f | %s\n",
                ts, conta_id + 1, operacao, valor, saldo_apos, obs);
        fflush(log_files[conta_id]);
    }
    pthread_mutex_unlock(&log_lock);
}

/* ─── Inicialização ─────────────────────────────────────────── */
void inicializar_banco(void) {
    /* Cria o diretório de extratos (silencia erro se já existir) */
    system("mkdir -p " LOG_DIR);

    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        contas[i].id    = i + 1;
        contas[i].saldo = SALDO_INICIAL;
        pthread_mutex_init(&contas[i].lock, NULL);

        /* Abre arquivo de log para a conta */
        char nome[64];
        snprintf(nome, sizeof(nome), LOG_DIR "/extrato_conta%d.txt", i + 1);
        log_files[i] = fopen(nome, "w");
        if (log_files[i] == NULL) {
            fprintf(stderr, "Erro ao abrir log da conta %d\n", i + 1);
        } else {
            fprintf(log_files[i],
                    "========== EXTRATO - CONTA %d ==========\n"
                    "Saldo inicial: R$ %.2f\n"
                    "========================================\n",
                    i + 1, SALDO_INICIAL);
            fflush(log_files[i]);
        }
    }
}

/* ─── Finalização ───────────────────────────────────────────── */
void finalizar_banco(void) {
    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        pthread_mutex_destroy(&contas[i].lock);
        if (log_files[i] != NULL) {
            fprintf(log_files[i],
                    "========================================\n"
                    "Saldo final:   R$ %.2f\n"
                    "========================================\n",
                    contas[i].saldo);
            fclose(log_files[i]);
        }
    }
    pthread_mutex_destroy(&log_lock);
}

/* ─── Operações Bancárias ───────────────────────────────────── */

/* Depósito na conta indicada (sempre permitido). */
void depositar(int conta_id, double valor) {
    Conta *c = &contas[conta_id];
    pthread_mutex_lock(&c->lock);

    c->saldo += valor;
    log_operacao(conta_id, "DEPOSITO", valor, c->saldo, "OK");

    pthread_mutex_unlock(&c->lock);
}

/* Saque da conta indicada.
   Retorna 1 em caso de sucesso, 0 se saldo insuficiente. */
int sacar(int conta_id, double valor) {
    Conta *c = &contas[conta_id];
    int sucesso = 0;

    pthread_mutex_lock(&c->lock);

    if (c->saldo >= valor) {
        c->saldo -= valor;
        log_operacao(conta_id, "SAQUE", -valor, c->saldo, "OK");
        sucesso = 1;
    } else {
        log_operacao(conta_id, "SAQUE (RECUSADO)", -valor, c->saldo,
                     "SALDO INSUFICIENTE");
    }

    pthread_mutex_unlock(&c->lock);
    return sucesso;
}

/* Consulta de saldo (leitura protegida por mutex).
   Retorna o saldo atual da conta. */
double consultar_saldo(int conta_id) {
    Conta *c = &contas[conta_id];
    double saldo;

    pthread_mutex_lock(&c->lock);

    saldo = c->saldo;
    log_operacao(conta_id, "CONSULTA SALDO", 0.0, saldo, "OK");

    pthread_mutex_unlock(&c->lock);
    return saldo;
}

/* Transferência entre contas.
   Para evitar deadlock, os locks são sempre adquiridos em ordem crescente de ID.
   Retorna 1 em caso de sucesso, 0 se saldo insuficiente na origem. */
int transferir(int origem_id, int destino_id, double valor) {
    if (origem_id == destino_id) return 0; /* transferência para si mesmo: ignora */

    /* Ordena aquisição de locks para prevenir deadlock */
    int primeiro = (origem_id < destino_id) ? origem_id : destino_id;
    int segundo  = (origem_id < destino_id) ? destino_id : origem_id;

    pthread_mutex_lock(&contas[primeiro].lock);
    pthread_mutex_lock(&contas[segundo].lock);

    int sucesso = 0;
    Conta *orig = &contas[origem_id];
    Conta *dest = &contas[destino_id];

    if (orig->saldo >= valor) {
        orig->saldo -= valor;
        dest->saldo += valor;

        char obs_orig[64], obs_dest[64];
        snprintf(obs_orig, sizeof(obs_orig), "PARA CONTA %d", destino_id + 1);
        snprintf(obs_dest, sizeof(obs_dest), "DE CONTA %d",   origem_id  + 1);

        log_operacao(origem_id,  "TRANSFERENCIA SAIDA",    -valor, orig->saldo, obs_orig);
        log_operacao(destino_id, "TRANSFERENCIA ENTRADA",   valor, dest->saldo, obs_dest);
        sucesso = 1;
    } else {
        char obs[80];
        snprintf(obs, sizeof(obs),
                 "SALDO INSUFICIENTE (tentativa para conta %d)", destino_id + 1);
        log_operacao(origem_id, "TRANSFER. (RECUSADA)", -valor, orig->saldo, obs);
    }

    pthread_mutex_unlock(&contas[segundo].lock);
    pthread_mutex_unlock(&contas[primeiro].lock);
    return sucesso;
}

#endif /* BANK_ACCOUNT_H */
