#include "symbols_table.hpp"

#include <vector>

std::vector<SymbolsTable::Symbol>& SymbolsTable::create_scope(Symbol symbol) {
    scope_stack.push_back({symbol});
    return scope_stack.back();
}
std::vector<SymbolsTable::Symbol>& SymbolsTable::create_scope() {
    scope_stack.push_back({});
    return scope_stack.back();
}

void SymbolsTable::pop_scope() {
    scope_stack.pop_back();  
}

