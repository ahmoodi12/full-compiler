#pragma once

#include "error_info.hpp"

#include <string>
#include <vector>

class SymbolsTable {
public:
    enum class SymbolKind {
        Variable,
        Function
    };

    struct Symbol {
        std::string name;
        std::string type;    // if kind == func then this is the return type
        SymbolKind kind;

        ErrorLocation loc;
        //Token& token;

        std::vector<Symbol> parameters;

        bool initialized = false;

    };

    std::vector<std::vector<Symbol>> scope_stack = {{}};   // each inner vector is its own scope

    std::vector<Symbol>& create_scope(Symbol symbol);
    std::vector<Symbol> &create_scope();

    void pop_scope();
};