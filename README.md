# labPTHREAD — Laboratório de POSIX Threads com Exclusão Mútua

> **Disciplina:** Arquitetura e Organização de Computadores (ACSO)  
> **Base original:** Joel Adams, Calvin College, Fall 2013  
> **Extensão:** Laboratório de múltiplas contas bancárias com exclusão mútua, operações aleatórias e log em arquivo.

---

## Sumário

- [Descrição do Projeto](#descrição-do-projeto)
- [Estrutura de Arquivos](#estrutura-de-arquivos)
- [Conceitos Abordados](#conceitos-abordados)
- [Como Compilar e Executar](#como-compilar-e-executar)
- [Arquitetura da Solução](#arquitetura-da-solução)
- [Operações Bancárias](#operações-bancárias)
- [Mecanismo de Log (Extrato)](#mecanismo-de-log-extrato)
- [Prevenção de Deadlock](#prevenção-de-deadlock)
- [Exemplos de Saída](#exemplos-de-saída)
- [Histórico de Commits](#histórico-de-commits)

---

## Descrição do Projeto

Este projeto estende o exercício clássico de **exclusão mútua com pthreads** para simular um sistema bancário com múltiplas contas operadas concorrentemente por várias threads.

### Requisitos implementados

| Requisito | Status |
|-----------|--------|
| Pelo menos 5 contas diferentes | ✅ `NUM_ACCOUNTS = 5` |
| Operação de Depósito | ✅ `depositar()` |
| Operação de Saque | ✅ `sacar()` |
| Operação de Consulta de Saldo | ✅ `consultar_saldo()` |
| Operação de Transferência entre Contas | ✅ `transferir()` |
| Seleção aleatória de operação por thread | ✅ `rand_r()` com semente única |
| Seleção aleatória de conta por thread | ✅ `rand_r() % NUM_ACCOUNTS` |
| Log (extrato) em arquivo por conta | ✅ `extratos/extrato_contaN.txt` |
| Restrição: saque sem saldo suficiente | ✅ verificado e logado |
| Restrição: transferência sem saldo suficiente | ✅ verificado e logado |

---

## Estrutura de Arquivos

```
labPTHREAD/
├── bankAccount.h        # Estruturas, variáveis e operações bancárias
├── mutualExclusion.c    # Programa principal com threads e simulação
├── Makefile             # Regras de compilação
├── extratos/            # Gerado em tempo de execução
│   ├── extrato_conta1.txt
│   ├── extrato_conta2.txt
│   ├── extrato_conta3.txt
│   ├── extrato_conta4.txt
│   └── extrato_conta5.txt
├── exemplo1.c           # Demos originais de pthreads
├── exemplo2.c
├── exemplo3.c
├── exemplo4.c
├── exemplo5.c
├── exemploDetach.c
├── exemploDetach2.c
└── soma.c
```

---

## Conceitos Abordados

### 1. Exclusão Mútua (`pthread_mutex_t`)
Cada conta possui seu próprio mutex (`lock` dentro da `struct Conta`). Isso garante que apenas uma thread por vez modifique o saldo de uma determinada conta, sem bloquear o acesso às demais.

### 2. Mutex Global de Log (`log_lock`)
Um segundo mutex protege a escrita nos arquivos de extrato, evitando que linhas de diferentes threads se entrelacem nos arquivos.

### 3. Criação e Sincronização de Threads
- **`pthread_create()`** — cria cada thread com um argumento `ArgThread` alocado dinamicamente (id + semente aleatória única).
- **`pthread_join()`** — a thread principal aguarda todas as filhas antes de exibir o resultado e finalizar.

### 4. Aleatoriedade Thread-Safe (`rand_r`)
A função `rand_r()` recebe um ponteiro para o estado local da thread (`unsigned int semente`), garantindo que cada thread gere sequências aleatórias independentes sem condição de corrida.

### 5. Prevenção de Deadlock (Ordenação de Locks)
A operação `transferir()` precisa travar **dois** mutexes simultaneamente. Para evitar deadlock, os locks são sempre adquiridos em ordem crescente de ID da conta (ver seção [Prevenção de Deadlock](#prevenção-de-deadlock)).

---

## Como Compilar e Executar

### Pré-requisitos
- GCC com suporte a C99
- POSIX Threads (`-lpthread`)

### Compilar

```bash
gcc -Wall -std=c99 -g mutualExclusion.c -o mutualExclusion -lpthread
```

Ou usando o Makefile:

```bash
make
```

### Executar

```bash
# Com número de threads especificado:
./mutualExclusion 8

# Com valor padrão (4 threads):
./mutualExclusion
```

### Limpar binários e extratos

```bash
make clean
```

---

## Arquitetura da Solução

### `bankAccount.h`

```
┌─────────────────────────────────────────────┐
│                  bankAccount.h               │
│                                              │
│  #define NUM_ACCOUNTS 5                      │
│  #define SALDO_INICIAL 1000.00               │
│  #define LOG_DIR "extratos"                  │
│                                              │
│  typedef struct {                            │
│      int             id;                     │
│      double          saldo;                  │
│      pthread_mutex_t lock;   ← por conta     │
│  } Conta;                                    │
│                                              │
│  Conta           contas[5];                  │
│  pthread_mutex_t log_lock;   ← global        │
│  FILE           *log_files[5];               │
│                                              │
│  inicializar_banco() / finalizar_banco()     │
│  depositar()  sacar()                        │
│  consultar_saldo()  transferir()             │
└─────────────────────────────────────────────┘
```

### `mutualExclusion.c`

```
main()
  │
  ├── inicializar_banco()          ← cria mutexes e arquivos de log
  │
  ├── pthread_create() × N        ← FORK: N threads criadas
  │     └── rotina_thread()
  │           └── loop 200×:
  │                 ├── rand_r() → sorteia operação (0-3)
  │                 ├── rand_r() → sorteia conta (0-4)
  │                 ├── rand_r() → sorteia valor (R$ 0,01 – 200,00)
  │                 └── chama depositar | sacar | consultar_saldo | transferir
  │
  ├── pthread_join() × N          ← JOIN: aguarda todas as threads
  │
  ├── exibe saldo final por conta
  │
  └── finalizar_banco()           ← fecha logs e destrói mutexes
```

---

## Operações Bancárias

### `depositar(conta_id, valor)`
- Sempre aceito (sem restrição de valor mínimo/máximo).
- Adquire o mutex da conta, incrementa o saldo, loga e libera.

### `sacar(conta_id, valor)`
- **Restrição:** o saldo da conta deve ser ≥ ao valor solicitado.
- Se aprovado: decrementa saldo e loga `SAQUE | OK`.
- Se recusado: **não** altera saldo e loga `SAQUE (RECUSADO) | SALDO INSUFICIENTE`.

### `consultar_saldo(conta_id)`
- Leitura protegida por mutex (evita leitura suja de valor parcialmente escrito).
- Retorna o saldo atual e loga `CONSULTA SALDO | OK`.

### `transferir(origem_id, destino_id, valor)`
- **Restrição:** saldo da conta de origem deve ser ≥ ao valor.
- Adquire **dois** mutexes (em ordem segura — ver próxima seção).
- Se aprovada: debita origem, credita destino, loga em ambas as contas.
- Se recusada: **não** altera nenhuma conta e loga `TRANSFER. (RECUSADA) | SALDO INSUFICIENTE`.

---

## Mecanismo de Log (Extrato)

Cada conta possui um arquivo de extrato dedicado em `extratos/extrato_contaN.txt`.  
O formato de cada linha é:

```
[TIMESTAMP]  Conta N | OPERAÇÃO              | Valor: ±XXXXX.XX | Saldo: XXXXX.XX | OBSERVAÇÃO
```

**Exemplo real de extrato (Conta 3):**

```
========== EXTRATO - CONTA 3 ==========
Saldo inicial: R$ 1000.00
========================================
[2026-06-09 20:03:24] Conta 3 | CONSULTA SALDO         | Valor:      +0.00 | Saldo:    1000.00 | OK
[2026-06-09 20:03:24] Conta 3 | TRANSFERENCIA ENTRADA  | Valor:     +58.04 | Saldo:    1058.04 | DE CONTA 4
[2026-06-09 20:03:24] Conta 3 | DEPOSITO               | Valor:     +81.66 | Saldo:    1139.70 | OK
[2026-06-09 20:03:24] Conta 3 | TRANSFERENCIA SAIDA    | Valor:    -184.48 | Saldo:    1001.47 | PARA CONTA 2
[2026-06-09 20:03:24] Conta 3 | SAQUE (RECUSADO)       | Valor:    -197.43 | Saldo:    1001.47 | SALDO INSUFICIENTE
...
========================================
Saldo final:   R$ 3554.95
========================================
```

> **Serialização:** O `log_lock` garante que nenhuma linha de log seja sobrescrita ou interrompida por outra thread, mesmo que duas threads operem em contas diferentes simultaneamente.

---

## Prevenção de Deadlock

A transferência entre contas exige que **dois mutexes** sejam adquiridos ao mesmo tempo. Isso abre espaço para deadlock se duas threads tentarem transferir entre as mesmas contas em sentidos opostos simultaneamente:

```
Thread A: lock(conta 1) → aguarda lock(conta 2)  ← bloqueada
Thread B: lock(conta 2) → aguarda lock(conta 1)  ← bloqueada
                                                     DEADLOCK!
```

**Solução adotada: Ordenação global de locks por ID**

```c
int primeiro = (origem_id < destino_id) ? origem_id : destino_id;
int segundo  = (origem_id < destino_id) ? destino_id : origem_id;

pthread_mutex_lock(&contas[primeiro].lock);   // sempre o menor ID primeiro
pthread_mutex_lock(&contas[segundo].lock);
```

Com essa estratégia, **toda thread que queira operar sobre as contas 1 e 3** (por exemplo) sempre trava a 1 antes da 3, eliminando o ciclo de espera e, portanto, o deadlock.

---

## Exemplos de Saída

### Terminal (8 threads)

```
=======================================================
  Sistema Bancario Multithreaded com Exclusao Mutua
=======================================================
  Contas:        5
  Threads:       8
  Trans./thread: 200
  Saldo inicial: R$ 1000.00 por conta
=======================================================

=======================================================
  SALDOS FINAIS
=======================================================
  Conta 1: R$    2481.65
  Conta 2: R$    1304.90
  Conta 3: R$    3554.95
  Conta 4: R$    1304.53
  Conta 5: R$    1316.80
-------------------------------------------------------
  Total geral: R$ 9962.83
  (Transferencias nao alteram o total; diferencas
   resultam de saques aprovados e recusados.)
=======================================================
  Extratos salvos em: ./extratos/extrato_contaN.txt
=======================================================
```

> **Por que o total ≠ R$ 5000,00?**  
> O saldo inicial total é R$ 5.000,00 (5 contas × R$ 1.000,00). As transferências redistribuem dinheiro sem alterá-lo. Os saques aprovados **retiram** dinheiro do sistema. Portanto, `total_final = total_inicial − soma_dos_saques_aprovados`.

---

## Histórico de Commits

| # | Hash | Mensagem |
|---|------|----------|
| 1 | `61aa68d` | `chore: estado original do laboratório POSIX Threads` |
| 2 | `ef88e4e` | `build: atualizar Makefile para C99 e adicionar limpeza de extratos` |
| 3 | `79bc9a9` | `feat(bankAccount): estender para 5 contas com mutex individual e log` |
| 4 | `266633c` | `feat(mutualExclusion): simulação aleatória com 4 operações e 5 contas` |
| 5 | *(este)* | `docs: adicionar README completo do projeto` |

---

## Referências

- POSIX Threads Programming — Blaise Barney, Lawrence Livermore National Laboratory  
- *Operating Systems: Three Easy Pieces* — Arpaci-Dusseau & Arpaci-Dusseau  
- `pthread_mutex_lock(3)`, `pthread_create(3)` — man pages Linux  
- Joel Adams, *Calvin College* — código-base original (Fall 2013)
