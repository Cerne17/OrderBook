# Simulador de Mercado com Livro de Ofertas

Trabalho final da disciplina **EEL670 – Linguagens de Programação** (UFRJ).
Autores: Miguel Cerne e João Costa.

Simulador de um mercado com **um único ativo**, organizado em torno de um livro de ofertas (*order book*). Participantes submetem ordens de compra e venda, o livro realiza o casamento (*matching*) e cada carteira é atualizada a cada negócio. O gerenciador é escrito em **C++17**; o comportamento dos agentes automáticos fica em um módulo **Python** integrado ao C++ **em memória**, via `pybind11/embed.h` (sem `system()`, `pipe()` ou processos externos).

## Arquitetura

```
┌───────────────────────────── C++ (gerenciador) ─────────────────────────────┐
│ main ── ConsoleInput (menu)                                                 │
│           │                                                                 │
│       MarketManager ── OrderBook   (livro de ofertas e casamento de ordens) │
│           │         ── Portfolio   (saldo e posição de cada participante)   │
│           │         ── StateFile   (carregar/salvar estado em TXT)          │
│           │                                                                 │
│       PythonBridge ── interpretador Python embarcado (pybind11)             │
└───────────┬─────────────────────────────────────────────────────────────────┘
            │ dicts (C++ ⇄ Python)
┌───────────▼────────────────── Python (python/agents/) ──────────────────────┐
│ generate_profile  → perfil do agente a partir de estilo, ajustes e semente  │
│ suggest_orders    → ordens sugeridas pelos agentes a cada rodada            │
│ compute_report    → relatório final da simulação                            │
└─────────────────────────────────────────────────────────────────────────────┘
```

### Componentes C++

| Componente      | Responsabilidade                                                        |
|-----------------|-------------------------------------------------------------------------|
| `MarketManager` | Coordena participantes, livro, carteiras, rodadas e agentes.            |
| `OrderBook`     | Mantém ordens de compra e venda e executa o casamento entre elas.       |
| `Portfolio`     | Guarda o saldo e a posição no ativo de um participante.                 |
| `PythonBridge`  | Inicializa o interpretador embarcado e converte dados entre C++ e Python. |
| `StateFile`     | Lê e grava o estado do mercado em arquivo TXT.                          |
| `ConsoleInput`  | Leitura e validação das entradas do menu.                               |

### Módulo Python (`python/agents/`)

O C++ envia e recebe apenas `dict`s; validação e lógica dos agentes ficam em Python.

| Módulo          | Conteúdo                                                                 |
|-----------------|--------------------------------------------------------------------------|
| `__init__.py`   | `generate_profile(style, overrides, seed)` e exportações do pacote.      |
| `profile.py`    | `Profile`: perfil imutável e sempre válido de um agente.                 |
| `styles.py`     | Estilos `Conservador`, `Moderado`, `Agressivo` e `StyleRegistry`.        |
| `validation.py` | `Side` e `FieldReader`: validação dos dados vindos do C++.               |
| `market.py`     | `MarketContext`, `AgentView` e `Suggestion`.                             |
| `suggester.py`  | `OrderSuggester`: decide a ordem de cada agente (`suggest_orders`).      |
| `report.py`     | `ReportCalculator`: relatório final (`compute_report`).                  |

#### Perfil de agente

Cada agente tem quatro parâmetros inteiros, sorteados dentro das faixas do estilo escolhido e reprodutíveis pela semente (`seed`):

| Parâmetro          | Faixa válida   | Significado                                  |
|--------------------|----------------|----------------------------------------------|
| `buy_bias_bps`     | 0 – 10 000     | Viés de compra, em bps (1 bps = 0,01%).      |
| `max_lot`          | 1 – 100        | Tamanho máximo do lote de uma ordem.         |
| `interval_rounds`  | 1 – 100        | Número de rodadas entre ordens.              |
| `price_margin_bps` | 0 – 1 000      | Margem de preço, em bps.                     |

Estilos: **Conservador** (lotes pequenos, ordens espaçadas, margens estreitas), **Moderado** (intermediário) e **Agressivo** (lotes grandes, ordens frequentes, margens largas). Os campos podem ser substituídos após o sorteio por `overrides`.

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

Ao iniciar, o programa exibe o menu:

| Opção | Ação                                    |
|-------|-----------------------------------------|
| 0     | Cadastrar participante                  |
| 1     | Consultar livro de ofertas              |
| 2     | Consultar carteira                      |
| 3     | Submeter ordem                          |
| 4     | Cancelar ordem                          |
| 5     | Executar N rodadas                      |
| 6     | Consultar resultado                     |
| 7     | Carregar estado a partir de arquivo TXT |
| 8     | Salvar e encerrar                       |

Fluxo típico: cadastre participantes (com estilo de agente, quando automáticos), submeta ordens manuais se quiser, execute rodadas para que os agentes negociem, consulte o livro e as carteiras e, ao final, veja o resultado. A opção `8` salva o estado em arquivo TXT antes de sair; a opção `7` o recarrega em uma execução futura. Exemplos em `data/` (`estado.txt` e `estado_corrompido.txt`, este último para testar a rejeição de arquivos inválidos).

## Testes

```bash
make test        # roda os testes Python e C++
make test-py     # testes Python (unittest)
make test-cpp    # testes C++ (build/run_tests)
pytest tests/python/   # alternativa para os testes Python
```

## Estrutura do repositório

```
.
├── Makefile
├── README.md
├── include/          # cabeçalhos C++
├── src/              # implementação C++ (inclui main.cpp)
├── python/agents/    # módulo Python dos agentes
├── tests/
│   ├── cpp/          # testes do OrderBook e do Portfolio
│   └── python/       # testes do módulo agents
└── data/             # arquivos de estado de exemplo
```

## Decisões de projeto

- **Python embarcado em vez de processo externo:** o interpretador roda no mesmo processo, via `pybind11/embed.h`; os dados cruzam a fronteira como `dict`s, sem serialização em texto nem `system()`/`pipe()`.
- **Validação na fronteira:** tudo o que vem do C++ é validado em Python (`FieldReader`, `Profile`), com `TypeError`/`ValueError` em caso de dado inválido.
- **Reprodutibilidade:** perfis são sorteados com semente explícita; a mesma semente gera o mesmo perfil.
- **Estratégias por estilo (padrão Strategy):** novos estilos entram em `styles.py` sem alterar o restante.
