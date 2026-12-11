CXX      := g++
CXXFLAGS := -std=c++23 -Wextra -Wall -I../include
DEBUGFLAGS := -O0 -g


.PHONY: init clean cli-debug test lexer parser validator optimizer encoder

BIN_DIR := ./bin

init:
	@mkdir -p $(BIN_DIR)

lexer: init
	$(CXX) $(CXXFLAGS) ./tests/lexer.cpp -lfmt -o $(BIN_DIR)/lexer

parser: init
	$(CXX) $(CXXFLAGS) ./tests/parser.cpp -lfmt -o $(BIN_DIR)/parser

validator: init
	$(CXX) $(CXXFLAGS) ./tests/validator.cpp -lfmt -o $(BIN_DIR)/validator

optimizer: init
	$(CXX) $(CXXFLAGS) ./tests/optimizer.cpp -lfmt -o $(BIN_DIR)/optimizer

encoder: init
	$(CXX) $(CXXFLAGS) ./tests/encoder.cpp -lfmt -o $(BIN_DIR)/encoders

cli: init
	$(CXX) $(CXXFLAGS) $(DEBUGFLAGS) ./app/main.cpp -I../include -o $(BIN_DIR)/anvil-asm

test: lexer parser validator optimizer encoder

all: test cli-debug

clean:
	rm -rf $(BIN_DIR)
