# Simulador de Mercado com Livro de Ofertas

Trabalho final da disciplina **EEL670 – Linguagens de Programação** (UFRJ).
Autores: Miguel Cerne e João Costa.

Simulador de um mercado com **um único ativo**, organizado em torno de um livro de ofertas (*order book*). Participantes submetem ordens de compra e venda, o livro realiza o casamento (*matching*) e cada carteira é atualizada a cada negócio. O gerenciador é escrito em **C++17**; o comportamento dos agentes automáticos fica em um módulo **Python** integrado ao C++ **em memória**, via `pybind11/embed.h` (sem `system()`, `pipe()` ou processos externos).

## Arquitetura

```mermaid
flowchart TB
    U([Usuário])

    subgraph CPP["C++ (gerenciador)"]
        MM["MarketManager<br/>menu, regras e rodadas"]
        CI["ConsoleInput<br/>leitura das entradas"]
        MS["MarketState<br/>estado da sessão"]
        OB["OrderBook<br/>livro de ofertas"]
        PF["Portfolio<br/>caixa e ações"]
        SF["StateFile<br/>salvar e carregar"]
        PB["PythonBridge<br/>Python embarcado (pybind11)"]
    end

    subgraph PY["Python (agents_py.py)"]
        GP["generate_profile<br/>perfil do agente"]
        SO["suggest_orders<br/>ordens de cada rodada"]
        CR["compute_report<br/>indicadores finais"]
    end

    TXT[("estado.txt")]

    U <-->|"opção / resultado"| MM
    MM --> CI
    MM --> MS
    MM --> SF
    MM --> PB
    MS --> OB
    MS --> PF
    SF <--> TXT
    PB <-->|"dicts em memória"| GP
    PB <--> SO
    PB <--> CR
```

### Componentes C++

| Componente      | Responsabilidade                                                        |
|-----------------|-------------------------------------------------------------------------|
| `MarketManager` | Coordena participantes, livro, carteiras, rodadas e agentes.            |
| `MarketState`   | Reúne ativo, livro, carteiras, negócios e contadores da sessão.         |
| `OrderBook`     | Mantém ordens de compra e venda e executa o casamento entre elas.       |
| `Portfolio`     | Guarda o saldo e a posição no ativo de um participante.                 |
| `PythonBridge`  | Inicializa o interpretador embarcado e converte dados entre C++ e Python. |
| `StateFile`     | Lê e grava o estado do mercado em arquivo TXT.                          |
| `ConsoleInput`  | Funções de leitura e validação das entradas do menu.                    |

### Módulo Python (`python/agents_py.py`)

O C++ importa `agents_py.py`, que expõe as três funções implementadas no pacote `python/agents/`. Os dados trafegam como `dict`s e listas, e o C++ valida todos os retornos.

| Arquivo         | Conteúdo                                                                 |
|-----------------|--------------------------------------------------------------------------|
| `__init__.py`   | Marca o diretório como pacote; as funções são expostas por `agents_py`.  |
| `styles.py`     | Faixas dos estilos e `generate_profile(style, overrides, seed)`.         |
| `suggester.py`  | `suggest_orders(context, agents, seed)`.                                 |
| `report.py`     | `compute_report(trades, portfolios, last_price_minor)`.                  |

#### Perfil de agente

Cada agente tem quatro parâmetros inteiros, sorteados dentro das faixas do estilo escolhido e reprodutíveis pela semente (`seed`):

| Parâmetro          | Faixa válida   | Significado                                  |
|--------------------|----------------|----------------------------------------------|
| `buy_bias_bps`     | 0 – 10 000     | Viés de compra, em bps (1 bps = 0,01%).      |
| `max_lot`          | 1 – 100        | Tamanho máximo do lote de uma ordem.         |
| `interval_rounds`  | 1 – 100        | Número de rodadas entre ordens.              |
| `price_margin_bps` | 0 – 1 000      | Desvio máximo da referência, em bps.         |

Estilos: **Conservador** (lotes pequenos, ordens espaçadas, margens estreitas), **Moderado** (intermediário) e **Agressivo** (lotes grandes, ordens frequentes, margens largas). No cadastro, os quatro ajustes são opcionais: um valor informado substitui o sorteado (`overrides`), e deixar vazio mantém o sorteio.

## Requisitos

- Linux (Debian/Ubuntu) com `g++` com suporte a C++17 e `make`.
- Python 3 com cabeçalhos de desenvolvimento e `pybind11`.

```bash
sudo apt install g++ make python3-dev python3-pybind11 zip
# ou, para o pybind11: pip install pybind11
```

`make` verifica as dependências (`check-deps`) e avisa se `pybind11` ou `python3-config` não forem encontrados. Para usar outro interpretador: `make PYTHON=python3.12 PY_CONFIG=python3.12-config`.

## Compilação e execução

```bash
make          # compila e gera o executável ./simulador_mercado
make run      # compila (se preciso) e executa
make clean    # remove build/, o executável e caches __pycache__
make dist     # gera EEL670_TrabalhoFinal_Joao_Miguel.zip para entrega
```

O caminho absoluto de `python/` é gravado no binário na compilação (`AGENTS_PY_DIR`). Se a pasta do projeto for movida, recompile com `make clean && make`.

## Menu

Ao iniciar, o programa pede o ticker, o preço de referência e o incremento mínimo de preço. Em seguida, exibe o menu:

| Opção | Ação                                    |
|-------|-----------------------------------------|
| 1     | Cadastrar participante                  |
| 2     | Consultar livro de ofertas              |
| 3     | Consultar carteira                      |
| 4     | Submeter ordem                          |
| 5     | Cancelar ordem                          |
| 6     | Executar N rodadas                      |
| 7     | Consultar resultado                     |
| 8     | Carregar estado a partir de arquivo TXT |
| 0     | Salvar e encerrar                       |

Fluxo típico: cadastre participantes (com estilo de agente, quando automáticos), submeta ordens manuais se quiser, execute rodadas para que os agentes negociem, consulte o livro e as carteiras e, ao final, veja o resultado. A opção `0` salva o estado em arquivo TXT antes de sair; a opção `8` o recarrega em uma execução futura. Exemplos em `data/` (`estado.txt` e `estado_corrompido.txt`, este último para testar a rejeição de arquivos inválidos).

## Estrutura do repositório

```
.
├── Makefile
├── README.md
├── include/          # cabeçalhos C++
├── src/              # implementação C++ (inclui main.cpp)
├── python/
│   ├── agents_py.py  # módulo importado pelo C++
│   └── agents/       # implementação das três funções
└── data/             # arquivos de estado de exemplo
```

## Decisões de projeto

- **Python embarcado em vez de processo externo:** o interpretador roda no mesmo processo, via `pybind11/embed.h`; os dados cruzam a fronteira como `dict`s, sem serialização em texto nem `system()`/`pipe()`.
- **Validação na fronteira:** o C++ valida as entradas do menu e confere tipos, campos e faixas de tudo o que o Python devolve (`PythonBridge`).
- **Reprodutibilidade:** perfis e ordens das rodadas são sorteados com semente explícita; as mesmas entradas e sementes geram os mesmos resultados.
- **Estilos como tabela de faixas:** as faixas de cada estilo ficam na tabela `STYLES` de `styles.py`. Um estilo novo também exige incluí-lo no C++: enum `AgentStyle`, `toString`, `parseStyle` e textos do menu.
