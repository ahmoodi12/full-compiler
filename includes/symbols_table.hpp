#pragma once

#include "error_info.hpp"

#include <string>
#include <vector>
#include <memory>

class SymbolsTable {
public:
    enum class Kind {
        Variable,
        Function
    };

    struct Symbol {
        std::string name;
        std::string type;    // if kind == func then this is the return type
        Kind kind;

        ErrorLocation loc;
        //Token& token;

        bool initialized = false;
    };

    std::vector<std::unique_ptr<Symbol>> all_symbols;   // 
    std::vector<std::vector<Symbol&>> scope_stack = {{}};   // each inner vector is its own scope

    Symbol& add_symbol(Symbol &symbol);

    SymbolsTable::Symbol *find_symbol(std::string name, std::string type, Kind kind, bool local_priority = 1);

    Symbol* find_symbol(std::string name, bool local_priority = 1);

    std::vector<Symbol&>& create_scope(Symbol symbol);
    std::vector<Symbol&>& create_scope();

    void pop_scope();
};