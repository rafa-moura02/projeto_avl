#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* categorias de evento que o sistema suporta */
int i;
typedef enum {
    ACIDENTE_TRANSITO   = 1,
    FALHA_SEMAFORO      = 2,
    INTERRUPCAO_ENERGIA = 3,
    ALAGAMENTO          = 4,
    INCENDIO            = 5
} TipoEvento;

typedef enum {
    ATIVO     = 0,
    RESOLVIDO = 1
} Status;

/* data e hora separados para facilitar a impressao formatada */
typedef struct {
    int dia, mes, ano;
    int hora, minuto, segundo;
} DataHora;

/*
 * No da arvore AVL.
 * O campo 'id' e a chave de ordenacao.
 * 'altura' e mantido automaticamente para calcular o fator de balanceamento.
 */
typedef struct No {
    int        id;
    TipoEvento tipo;
    int        severidade;
    DataHora   timestamp;
    char       regiao[64];
    Status     status;
    int        altura;
    struct No *esq;
    struct No *dir;
} No;

/* contadores globais usados ao longo de toda a execucao */
static int proximoID     = 1;
static int totalRotacoes = 0;

/* ----------------------------------------------------------------
   funcoes de apoio — leitura, impressao e conversao de tipos
---------------------------------------------------------------- */

/* retorna o nome legivel do tipo de evento */
const char *nomeTipo(TipoEvento t) {
    switch (t) {
        case ACIDENTE_TRANSITO:    return "Acidente de Transito";
        case FALHA_SEMAFORO:       return "Falha em Semaforo";
        case INTERRUPCAO_ENERGIA:  return "Interrupcao de Energia";
        case ALAGAMENTO:           return "Alagamento";
        case INCENDIO:             return "Incendio";
        default:                   return "Desconhecido";
    }
}

const char *nomeStatus(Status s) {
    return (s == ATIVO) ? "Ativo" : "Resolvido";
}

/* captura o momento exato do registro do evento */
DataHora agora(void) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    DataHora dh;
    dh.dia     = tm->tm_mday;
    dh.mes     = tm->tm_mon + 1;
    dh.ano     = tm->tm_year + 1900;
    dh.hora    = tm->tm_hour;
    dh.minuto  = tm->tm_min;
    dh.segundo = tm->tm_sec;
    return dh;
}

void linha(void) {
    printf("--------------------------------------------------\n");
}

/* le um inteiro do teclado e rejeita entradas fora do intervalo */
int lerInteiro(const char *prompt, int min, int max) {
    int val;
    char buf[32];
    while (1) {
        printf("%s", prompt);
        if (fgets(buf, sizeof(buf), stdin) == NULL) continue;
        if (sscanf(buf, "%d", &val) == 1 && val >= min && val <= max)
            return val;
        printf("Valor invalido. Digite entre %d e %d: ", min, max);
    }
}

void lerString(const char *prompt, char *dest, int maxLen) {
    printf("%s", prompt);
    if (fgets(dest, maxLen, stdin) != NULL)
        dest[strcspn(dest, "\n")] = '\0';
}

/* imprime todos os campos de um evento formatados */
void exibirEvento(No *n) {
    if (n == NULL) return;
    printf("  ID         : %d\n",    n->id);
    printf("  Tipo       : %s\n",    nomeTipo(n->tipo));
    printf("  Severidade : %d / 5\n", n->severidade);
    printf("  Regiao     : %s\n",    n->regiao);
    printf("  Status     : %s\n",    nomeStatus(n->status));
    printf("  Registrado : %02d/%02d/%04d %02d:%02d:%02d\n",
           n->timestamp.dia, n->timestamp.mes, n->timestamp.ano,
           n->timestamp.hora, n->timestamp.minuto, n->timestamp.segundo);
    linha();
}

/* ----------------------------------------------------------------
   nucleo da AVL — balanceamento e rotacoes
---------------------------------------------------------------- */

/* retorna 0 para no nulo, evita acesso invalido */
int altura(No *n) {
    return n ? n->altura : 0;
}

int max2(int a, int b) {
    return a > b ? a : b;
}

/* fator de balanceamento: altura_esq - altura_dir, deve ficar em [-1, 1] */
int fb(No *n) {
    return n ? altura(n->esq) - altura(n->dir) : 0;
}

void atualizaAltura(No *n) {
    if (n)
        n->altura = 1 + max2(altura(n->esq), altura(n->dir));
}

/*
 * rotacao simples para a direita — usada quando o lado esquerdo esta pesado.
 * o filho esquerdo (x) sobe e o no atual (y) desce para a direita de x.
 */
No *rotDir(No *y) {
    No *x  = y->esq;
    No *t  = x->dir;
    x->dir = y;
    y->esq = t;
    atualizaAltura(y);
    atualizaAltura(x);
    totalRotacoes++;
    return x;
}

/*
 * rotacao simples para a esquerda — simetrica da rotDir.
 * usada quando o lado direito esta mais pesado.
 */
No *rotEsq(No *x) {
    No *y  = x->dir;
    No *t  = y->esq;
    y->esq = x;
    x->dir = t;
    atualizaAltura(x);
    atualizaAltura(y);
    totalRotacoes++;
    return y;
}

/*
 * verifica se o no ficou desbalanceado e aplica a rotacao correta.
 * chamado toda vez que inserimos ou removemos um no.
 *
 * os quatro casos possiveis:
 *   esq-esq  -> rotacao simples para a direita
 *   esq-dir  -> rotacao dupla: primeiro esquerda no filho, depois direita
 *   dir-dir  -> rotacao simples para a esquerda
 *   dir-esq  -> rotacao dupla: primeiro direita no filho, depois esquerda
 */
No *balancear(No *n) {
    atualizaAltura(n);
    int f = fb(n);

    if (f > 1  && fb(n->esq) >= 0) return rotDir(n);
    if (f > 1  && fb(n->esq) <  0) { n->esq = rotEsq(n->esq); return rotDir(n); }
    if (f < -1 && fb(n->dir) <= 0) return rotEsq(n);
    if (f < -1 && fb(n->dir) >  0) { n->dir = rotDir(n->dir); return rotEsq(n); }

    return n;
}

/* ----------------------------------------------------------------
   operacoes basicas da arvore — inserir, remover, buscar
---------------------------------------------------------------- */

/* aloca e inicializa um novo no com os dados do evento */
No *novoNo(int id, TipoEvento tipo, int sev, const char *regiao) {
    No *n = (No *)malloc(sizeof(No));
    if (!n) { printf("Erro: sem memoria.\n"); exit(1); }
    n->id         = id;
    n->tipo       = tipo;
    n->severidade = sev;
    n->timestamp  = agora();
    strncpy(n->regiao, regiao, 63);
    n->regiao[63] = '\0';
    n->status     = ATIVO;
    n->altura     = 1;
    n->esq        = NULL;
    n->dir        = NULL;
    return n;
}

/*
 * insercao recursiva na AVL.
 * desce pela arvore comparando IDs ate achar o lugar certo,
 * depois rebalanceia no caminho de volta.
 */
No *inserir(No *raiz, int id, TipoEvento tipo, int sev,
            const char *regiao, int *ok) {
    if (!raiz) { *ok = 1; return novoNo(id, tipo, sev, regiao); }
    if      (id < raiz->id) raiz->esq = inserir(raiz->esq, id, tipo, sev, regiao, ok);
    else if (id > raiz->id) raiz->dir = inserir(raiz->dir, id, tipo, sev, regiao, ok);
    else                    { *ok = 0; return raiz; } /* id duplicado, nao insere */
    return balancear(raiz);
}

/* retorna o no com o menor ID na subarvore — usado na remocao */
No *menorNo(No *n) {
    while (n->esq) n = n->esq;
    return n;
}

/*
 * remocao recursiva.
 * so permite remover eventos com status Resolvido.
 * quando o no tem dois filhos, substitui pelo sucessor em-ordem
 * (menor no da subarvore direita) e remove esse sucessor la de baixo.
 */
No *remover(No *raiz, int id, int *ok) {
    if (!raiz) { *ok = 0; return NULL; }

    if      (id < raiz->id) raiz->esq = remover(raiz->esq, id, ok);
    else if (id > raiz->id) raiz->dir = remover(raiz->dir, id, ok);
    else {
        if (raiz->status != RESOLVIDO) {
            printf("Erro: so e possivel remover eventos com status Resolvido.\n");
            *ok = -1;
            return raiz;
        }
        *ok = 1;

        /* no com um filho ou nenhum: substitui direto */
        if (!raiz->esq || !raiz->dir) {
            No *temp = raiz->esq ? raiz->esq : raiz->dir;
            free(raiz);
            return temp;
        }

        /* no com dois filhos: copia dados do sucessor e remove ele */
        No *suc = menorNo(raiz->dir);
        raiz->id         = suc->id;
        raiz->tipo       = suc->tipo;
        raiz->severidade = suc->severidade;
        raiz->timestamp  = suc->timestamp;
        raiz->status     = suc->status;
        strncpy(raiz->regiao, suc->regiao, 63);
        int aux = 1;
        raiz->dir = remover(raiz->dir, suc->id, &aux);
    }
    return balancear(raiz);
}

/* busca binaria pelo ID — O(log n) */
No *buscar(No *raiz, int id) {
    if (!raiz || raiz->id == id) return raiz;
    return id < raiz->id ? buscar(raiz->esq, id) : buscar(raiz->dir, id);
}

/* gera o proximo ID disponivel que nao esteja em uso na arvore */
int gerarID(No *raiz) {
    while (buscar(raiz, proximoID)) proximoID++;
    return proximoID++;
}

/* ----------------------------------------------------------------
   consultas — percursos na arvore com filtros
---------------------------------------------------------------- */

/* percurso em-ordem: visita esq -> raiz -> dir, garante ordem crescente de ID */
void listarEmOrdem(No *raiz) {
    if (!raiz) return;
    listarEmOrdem(raiz->esq);
    exibirEvento(raiz);
    listarEmOrdem(raiz->dir);
}

/* em-ordem com filtro de severidade — percorre tudo, exibe so os que passam */
void consultaSeveridade(No *raiz, int smin, int smax) {
    if (!raiz) return;
    consultaSeveridade(raiz->esq, smin, smax);
    if (raiz->status == ATIVO &&
        raiz->severidade >= smin &&
        raiz->severidade <= smax)
        exibirEvento(raiz);
    consultaSeveridade(raiz->dir, smin, smax);
}

/* em-ordem com filtro de regiao — resultado ja sai ordenado por ID */
void consultaRegiao(No *raiz, const char *reg) {
    if (!raiz) return;
    consultaRegiao(raiz->esq, reg);
    if (raiz->status == ATIVO && strcasecmp(raiz->regiao, reg) == 0)
        exibirEvento(raiz);
    consultaRegiao(raiz->dir, reg);
}

/*
 * busca por intervalo de ID com poda de galhos.
 * se o ID do no atual ja e maior que imax, nao precisa ir para a direita.
 * se e menor que imin, nao precisa ir para a esquerda.
 * isso evita visitar nos desnecessarios.
 */
void consultaIntervaloID(No *raiz, int imin, int imax) {
    if (!raiz) return;
    if (raiz->id > imin) consultaIntervaloID(raiz->esq, imin, imax);
    if (raiz->id >= imin && raiz->id <= imax) exibirEvento(raiz);
    if (raiz->id < imax) consultaIntervaloID(raiz->dir, imin, imax);
}

/* ----------------------------------------------------------------
   atualizacoes — modificam campos sem mexer na estrutura da arvore
---------------------------------------------------------------- */

/* muda o status de Ativo para Resolvido. retorna 0 se nao encontrou */
int marcarResolvido(No *raiz, int id) {
    No *n = buscar(raiz, id);
    if (!n) return 0;
    if (n->status == RESOLVIDO) {
        printf("Evento ja esta Resolvido.\n");
        return -1;
    }
    n->status = RESOLVIDO;
    return 1;
}

/* severidade so pode ser alterada em eventos ainda ativos */
int alterarSeveridade(No *raiz, int id, int nova) {
    No *n = buscar(raiz, id);
    if (!n) return 0;
    if (n->status == RESOLVIDO) {
        printf("Erro: evento Resolvido nao pode ser alterado.\n");
        return -1;
    }
    n->severidade = nova;
    return 1;
}

/* ----------------------------------------------------------------
   metricas — estatisticas da arvore em tempo real
---------------------------------------------------------------- */

int contarNos(No *n) {
    return n ? 1 + contarNos(n->esq) + contarNos(n->dir) : 0;
}

int contarAtivos(No *n) {
    return n ? (n->status == ATIVO) + contarAtivos(n->esq) + contarAtivos(n->dir) : 0;
}

/* soma os fatores de balanceamento absolutos para calcular a media depois */
double somaFB(No *n, int *cnt) {
    if (!n) return 0;
    (*cnt)++;
    int v = fb(n);
    return (v < 0 ? -v : v) + somaFB(n->esq, cnt) + somaFB(n->dir, cnt);
}

void exibirMetricas(No *raiz) {
    int    total  = contarNos(raiz);
    int    ativos = contarAtivos(raiz);
    int    cnt    = 0;
    double media  = 0;
    if (total > 0) {
        double soma = somaFB(raiz, &cnt);
        media = soma / cnt;
    }
    linha();
    printf("  Metricas da Arvore AVL\n");
    linha();
    printf("  Altura total       : %d\n", altura(raiz));
    printf("  Total de nos       : %d\n", total);
    printf("  Eventos ativos     : %d\n", ativos);
    printf("  Eventos resolvidos : %d\n", total - ativos);
    printf("  FB medio           : %.2f\n", media);
    printf("  Total de rotacoes  : %d\n", totalRotacoes);
    linha();
}

/* libera toda a memoria da arvore em pos-ordem */
void liberar(No *n) {
    if (!n) return;
    liberar(n->esq);
    liberar(n->dir);
    free(n);
}

/* ----------------------------------------------------------------
   dados de demonstracao
---------------------------------------------------------------- */

void carregarDemo(No **raiz) {
    struct { TipoEvento t; int s; const char *r; } demo[] = {
        { ACIDENTE_TRANSITO,   4, "Centro"      },
        { INCENDIO,            5, "Boca do Rio" },
        { ALAGAMENTO,          3, "Itapua"      },
        { FALHA_SEMAFORO,      2, "Pituba"      },
        { INTERRUPCAO_ENERGIA, 4, "Liberdade"   },
        { ACIDENTE_TRANSITO,   1, "Brotas"      },
        { ALAGAMENTO,          5, "Periperi"    },
        { INCENDIO,            3, "Centro"      },
    };
    int n = sizeof(demo) / sizeof(demo[0]);
    for ( i = 0; i < n; i++) {
        int ok = 0;
        int id = gerarID(*raiz);
        *raiz  = inserir(*raiz, id, demo[i].t, demo[i].s, demo[i].r, &ok);
    }
    printf("%d eventos de demonstracao carregados.\n", n);
}

/* ----------------------------------------------------------------
   menus — interface de texto com o usuario
---------------------------------------------------------------- */

void menuCadastros(No **raiz) {
    int op;
    do {
        printf("\n");
        linha();
        printf("  CADASTROS\n");
        linha();
        printf("  1. Registrar novo evento\n");
        printf("  2. Remover evento resolvido\n");
        printf("  0. Voltar\n");
        linha();
        op = lerInteiro("  Opcao: ", 0, 2);

        if (op == 1) {
            printf("\n");
            linha();
            printf("  Tipos de evento:\n");
            printf("  1. Acidente de Transito\n");
            printf("  2. Falha em Semaforo\n");
            printf("  3. Interrupcao de Energia\n");
            printf("  4. Alagamento\n");
            printf("  5. Incendio\n");
            linha();
            int tipo = lerInteiro("  Tipo: ", 1, 5);
            int sev  = lerInteiro("  Severidade (1 a 5): ", 1, 5);
            char reg[64];
            lerString("  Regiao: ", reg, sizeof(reg));

            int id = gerarID(*raiz);
            int ok = 0;
            *raiz  = inserir(*raiz, id, (TipoEvento)tipo, sev, reg, &ok);
            if (ok) printf("Evento registrado com ID %d.\n", id);
            else    printf("Erro ao registrar evento.\n");

        } else if (op == 2) {
            int id = lerInteiro("  ID do evento: ", 1, 999999);
            int ok = 0;
            *raiz  = remover(*raiz, id, &ok);
            if      (ok == 1)  printf("Evento %d removido.\n", id);
            else if (ok == 0)  printf("Evento nao encontrado.\n");
        }

    } while (op != 0);
}

void menuConsultas(No *raiz) {
    int op;
    do {
        printf("\n");
        linha();
        printf("  CONSULTAS\n");
        linha();
        printf("  1. Buscar por ID\n");
        printf("  2. Listar ativos por severidade\n");
        printf("  3. Buscar por intervalo de ID\n");
        printf("  0. Voltar\n");
        linha();
        op = lerInteiro("  Opcao: ", 0, 3);

        if (op == 1) {
            int id = lerInteiro("  ID: ", 1, 999999);
            No *n  = buscar(raiz, id);
            printf("\n");
            linha();
            if (n) exibirEvento(n);
            else   printf("Evento nao encontrado.\n");

        } else if (op == 2) {
            int smin = lerInteiro("  Severidade minima (1-5): ", 1, 5);
            int smax = lerInteiro("  Severidade maxima (1-5): ", smin, 5);
            printf("\n");
            linha();
            printf("  Eventos ativos | severidade %d a %d\n", smin, smax);
            linha();
            consultaSeveridade(raiz, smin, smax);

        } else if (op == 3) {
            int imin = lerInteiro("  ID minimo: ", 1, 999999);
            int imax = lerInteiro("  ID maximo: ", imin, 999999);
            printf("\n");
            linha();
            printf("  Eventos com ID entre %d e %d\n", imin, imax);
            linha();
            consultaIntervaloID(raiz, imin, imax);
        }

    } while (op != 0);
}

void menuRelatorios(No *raiz) {
    int op;
    do {
        printf("\n");
        linha();
        printf("  RELATORIOS\n");
        linha();
        printf("  1. Eventos ativos por regiao\n");
        printf("  0. Voltar\n");
        linha();
        op = lerInteiro("  Opcao: ", 0, 1);

        if (op == 1) {
            char reg[64];
            lerString("  Regiao: ", reg, sizeof(reg));
            printf("\n");
            linha();
            printf("  Eventos ativos em: %s\n", reg);
            linha();
            consultaRegiao(raiz, reg);
        }

    } while (op != 0);
}

void menuAtualizacoes(No *raiz) {
    int op;
    do {
        printf("\n");
        linha();
        printf("  ATUALIZACOES\n");
        linha();
        printf("  1. Marcar evento como Resolvido\n");
        printf("  2. Alterar severidade de evento\n");
        printf("  0. Voltar\n");
        linha();
        op = lerInteiro("  Opcao: ", 0, 2);

        if (op == 1) {
            int id = lerInteiro("  ID do evento: ", 1, 999999);
            int r  = marcarResolvido(raiz, id);
            if      (r == 1) printf("Evento %d marcado como Resolvido.\n", id);
            else if (r == 0) printf("Evento nao encontrado.\n");

        } else if (op == 2) {
            int id  = lerInteiro("  ID do evento: ", 1, 999999);
            int sev = lerInteiro("  Nova severidade (1-5): ", 1, 5);
            int r   = alterarSeveridade(raiz, id, sev);
            if      (r == 1) printf("Severidade do evento %d atualizada para %d.\n", id, sev);
            else if (r == 0) printf("Evento nao encontrado.\n");
        }

    } while (op != 0);
}

/* ----------------------------------------------------------------
   main
---------------------------------------------------------------- */

int main(void) {
    No  *raiz = NULL;
    int  op   = -1;

    printf("\n");
    linha();
    printf("  Sistema de Eventos Criticos - Cidade Inteligente\n");
    linha();
    printf("  Carregar dados de demonstracao? (1 = Sim, 0 = Nao): ");
    if (lerInteiro("", 0, 1))
        carregarDemo(&raiz);

    do {
        printf("\n");
        linha();
        printf("  MENU PRINCIPAL\n");
        linha();
        printf("  1. Cadastros\n");
        printf("  2. Consultas\n");
        printf("  3. Relatorios\n");
        printf("  4. Atualizacoes\n");
        printf("  5. Metricas da arvore\n");
        printf("  6. Listar todos os eventos\n");
        printf("  0. Sair\n");
        linha();
        op = lerInteiro("  Opcao: ", 0, 6);

        switch (op) {
            case 1: menuCadastros(&raiz);   break;
            case 2: menuConsultas(raiz);    break;
            case 3: menuRelatorios(raiz);   break;
            case 4: menuAtualizacoes(raiz); break;
            case 5: exibirMetricas(raiz);   break;
            case 6:
                printf("\n");
                linha();
                printf("  Todos os eventos (ordenados por ID)\n");
                linha();
                if (!raiz) printf("  Nenhum evento cadastrado.\n");
                else       listarEmOrdem(raiz);
                break;
            case 0:
                liberar(raiz);
                printf("\nSistema encerrado.\n\n");
                break;
        }

    } while (op != 0);

    return 0;
}
