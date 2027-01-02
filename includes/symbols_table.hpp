#pragma once

#include "error_info.hpp"

#include <string>
#include <vector>
#include <memory>

namespace SemanticAst{struct Statement;}

class SymbolsTable {
public:
    enum class Kind {
        Variable,
        Function,
        None
    };

    struct Symbol {
        std::string name;
        std::string type;    // if kind == func then this is the return type
        Kind kind;

        // used if the symbol is a ptr
        Symbol* ptr = nullptr;
        int ptr_depth = 0;

        const ErrorLocation& loc;
        SemanticAst::Statement* source = nullptr;

        bool initialized = false;

        Symbol(const ErrorLocation& Loc) : loc(Loc) {}
    };

    std::vector<std::unique_ptr<Symbol>> all_symbols;   // 
    std::vector<std::vector<Symbol*>> scope_stack = {{}};   // each inner vector is its own scope

    bool permit_global_overshadowing = 1;

    Symbol& add_symbol(Symbol &symbol);

    Symbol *find_in_scope(std::string name, std::vector<Symbol*> &scope, std::string type = "", Kind kind = Kind::None);

    Symbol *find_symbol(std::string name, std::string type = "", Kind kind = Kind::None);

    bool is_declared(std::string name);

    std::vector<Symbol*>& create_scope(Symbol symbol);
    std::vector<Symbol*>& create_scope();

    void pop_scope();
};