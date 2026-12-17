#include "semantic_analyzer.hpp"
#include "semantic_config_loader.hpp"
#include "symbols_table.hpp"
#include "utils.hpp"
#include "error_info.hpp"

void SemanticAnalyzer::run(std::vector<ASTNode>& input) {
    for (auto& node : input) {
        analyze_node(node);
    }
}

void SemanticAnalyzer::check_capture(std::unordered_set<std::string>& captures, std::string& capture, std::string& stmt) {
    if (!captures.contains(capture)) {
        utils::error(ErrorInfo{stmt + " needs to have a '" + capture + "' capture.", {&parser_config}}, cxt);
    }
}
void SemanticAnalyzer::check_capture(std::unordered_set<std::string>& captures, std::string&& capture, std::string& stmt) {
    if (!captures.contains(capture)) {
        utils::error(ErrorInfo{stmt + " needs to have a '" + capture + "' capture.", {&parser_config}}, cxt);
    }
}

void SemanticAnalyzer::validate_parser_grammar() {
    for (auto& rule : parser.grammar_rules) {
        std::unordered_set<std::string> captures;
        for (auto& node : rule.pattern){
            if (node.var) {
                for (auto& var_node : node.var->pattern) {
                    if (var_node.capture_name != "") {
                        captures.emplace(var_node.capture_name);
                    }
                }
            }
            if (node.capture_name != "") {
                captures.emplace(node.capture_name);
            }
        }
        
        for (auto& [stmt, required_captures] : stmt_captures) {
            for (auto& capture : required_captures) {
                check_capture(captures, capture, (std::string&)stmt);
            }
        }

        if (rule.statement == "function stmt") {
            check_capture(captures, "func name", rule.statement);
            check_capture(captures, "return type", rule.statement);
            // TODO find a way to handle function arguments.
            check_capture(captures, "func args", rule.statement);
        }
    }
}

void SemanticAnalyzer::analyze_node(ASTNode &node) {
    if (node.token.label == "declaration stmt") {
        SymbolsTable::Symbol variable;

        variable.kind = SymbolsTable::SymbolKind::Variable;
        variable.name = node.captures["var name"]->token.label;
        variable.type = node.captures["type"]->token.label;

        if (node.captures.contains("value")) {
            // TODO add expr handling then type checking
        }

        symbols_table.scope_stack[-1].push_back(std::move(variable));
    }
    if (node.token.label == "function stmt") {

    }

    if (node.token.label == "if stmt") {
        // TODO don't forget passing on the condition info and stuff
        symbols_table.create_scope();
    }
}

SemanticAnalyzer::SemanticAnalyzer(
    std::filesystem::path Parser_config, 
    Parser& parser, 
    CompilerCxt& Cxt) 
    : parser_config(Parser_config), parser(parser), cxt(Cxt), config_loader(Cxt) {
    validate_parser_grammar();
}