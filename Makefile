# ============================================================
# EEL670 - Trabalho Final
# Autores: Miguel Cerne & João Costa
#
# Alvos principais:
# - make
# - make run
# - make dist
# - make clean
#
# Dependências (Debian/Ubuntu):
# - sudo apt install g++ make python3-dev python3-pybind11 zip
# - (ou: pip install pybind11)
# ============================================================

CXX ?= g++
PYTHON ?= python3
PY_CONFIG ?= python3-config

TARGET := simulador_mercado
SRC_DIR := src
INCLUDE_DIR := include
PYTHON_DIR := python
BUILD_DIR := build

DIST_NAME := EEL670_TrabalhoFinal_Joao_Miguel
DIST_FILES := Makefile README.md $(INCLUDE_DIR) $(SRC_DIR) $(PYTHON_DIR) data

# ------------------------------------------------------------
# Python embarcado (pybind11/embed.h)
# ------------------------------------------------------------
# `python3 -m pybind11 --includes` ja inclui os headers do proprio Python.
PYBIND11_INCLUDES := $(shell $(PYTHON) -m pybind11 --includes 2>/dev/null)
 
# A partir do Python 3.8, `--ldflags` sozinho NAO inclui -lpython3.x;
# para embarcar o interpretador e preciso `--embed`. O fallback cobre 3.7-.
PYTHON_LDLIBS := $(shell $(PY_CONFIG) --ldflags --embed 2>/dev/null || $(PY_CONFIG) --ldflags 2>/dev/null)
 
# Caminho absoluto de python/, resolvido na maquina que compila. O PythonBridge
# insere esse diretorio no sys.path antes de importar agents_py.
AGENTS_PY_DIR := $(abspath $(PYTHON_DIR))
 
# ------------------------------------------------------------
# Flags
# ------------------------------------------------------------
CPPFLAGS := -I$(INCLUDE_DIR) $(PYBIND11_INCLUDES) -DAGENTS_PY_DIR=\"$(AGENTS_PY_DIR)\"
 
# -fvisibility=hidden evita os avisos do GCC sobre classes que guardam
# py::object como membro ("declared with greater visibility...").
# -MMD -MP geram dependencias de headers automaticamente (arquivos .d).
CXXFLAGS ?= -O2
CXXFLAGS += -std=c++17 -Wall -Wextra -Wpedantic -fvisibility=hidden -MMD -MP
 
LDLIBS := $(PYTHON_LDLIBS)
 
# ------------------------------------------------------------
# Fontes e objetos
# ------------------------------------------------------------
SRCS      := $(wildcard $(SRC_DIR)/*.cpp)
OBJS      := $(SRCS:$(SRC_DIR)/%.cpp=$(BUILD_DIR)/%.o)
DEPS      := $(OBJS:.o=.d)
 
.PHONY: all run check-deps dist clean
 
all: $(TARGET)
 
$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDLIBS)
 
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp | check-deps $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@
 
$(BUILD_DIR):
	mkdir -p $@
 
run: $(TARGET)
	./$(TARGET)
 
# ------------------------------------------------------------
# Utilitarios
# ------------------------------------------------------------
check-deps:
	@if [ -z "$(strip $(PYBIND11_INCLUDES))" ]; then \
		echo "Erro: pybind11 nao encontrado para '$(PYTHON)'."; \
		echo "Instale com 'sudo apt install python3-pybind11' ou 'pip install pybind11'."; \
		exit 1; \
	fi
	@if [ -z "$(strip $(PYTHON_LDLIBS))" ]; then \
		echo "Erro: '$(PY_CONFIG)' nao encontrado. Instale 'python3-dev'."; \
		exit 1; \
	fi
 
dist: clean
	rm -f $(DIST_NAME).zip
	zip -r $(DIST_NAME).zip $(wildcard $(DIST_FILES)) \
		-x '*/__pycache__/*' '*.pyc' '*.tmp'
	@echo "Pacote gerado: $(DIST_NAME).zip"
 
clean:
	rm -rf $(BUILD_DIR) $(TARGET)
	find . -name '__pycache__' -type d -prune -exec rm -rf {} +
 
-include $(DEPS)