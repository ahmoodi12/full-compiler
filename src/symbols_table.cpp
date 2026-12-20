#include "symbols_table.hpp"

#include <vector>
#include <memory>
#include <ranges>

// adds a symbol to the last scope and returns its ref
// WARNING moves symbol and invalidates whatever param u gave it.
SymbolsTable::Symbol& SymbolsTable::add_symbol(Symbol& symbol) {   
    all_symbols.push_back(std::make_unique<Symbol>(std::move(symbol)));
    scope_stack.back().push_back(*all_symbols.back());
    return *all_symbols.back();
}

SymbolsTable::Symbol* SymbolsTable::find_symbol(std::string name, std::string type, Kind kind, bool local_priority) {
    // if locals overshadow globals then i go thruogh the list backwards since i return the first found variable.
    // when reversed the stack starts at the deepest scope and goes outwards.
    for (std::size_t i = 0; i < scope_stack.size(); ++i) {
        auto& scope = scope_stack[local_priority ? scope_stack.size() - 1 - i : i];
        auto it = std::find_if(
            scope.begin(),
            scope.end(),
            [&](const SymbolsTable::Symbol& symbol) {
                return symbol.name == name &&
                    symbol.type == type &&
                    symbol.kind == kind;
            }
        );
        if (it != scope.end()) {
            return &(*it);
        }
    }
    return nullptr;
}

SymbolsTable::Symbol* SymbolsTable::find_symbol(std::string name, bool local_priority) {
    for (std::size_t i = 0; i < scope_stack.size(); ++i) {
        auto& scope = scope_stack[local_priority ? scope_stack.size() - 1 - i : i];
        auto it = std::find_if(
            scope.begin(),
            scope.end(),
            [&](const SymbolsTable::Symbol& symbol) {
                return symbol.name == name;
            }
        );
        if (it != scope.end()) {
            return &(*it);
        }
    }
    return nullptr;
}


std::vector<SymbolsTable::Symbol&>& SymbolsTable::create_scope(Symbol symbol) {
    all_symbols.push_back(std::make_unique<Symbol>(symbol));
    scope_stack.back().push_back(*all_symbols.back());
    return scope_stack.back();
}
std::vector<SymbolsTable::Symbol&>& SymbolsTable::create_scope() {
    scope_stack.push_back({});
    return scope_stack.back();
}

void SymbolsTable::pop_scope() {
    scope_stack.pop_back();  
}

