CXX      := g++
CXXFLAGS := -std=c++23 -Wextra -Wall -I../include


.PHONY: init clean lexer parser validator optimizer encoder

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
	$(CXX) $(CXXFLAGS) -O3 -march=native -mtune=native -flto ./app/main.cpp -I../include -o $(BIN_DIR)/anvil

all: lexer parser validator optimizer

clean:
	rm -rf $(BIN_DIR)
