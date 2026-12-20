#pragma once

#include "symbols_table.hpp"
#include "semantic_config_loader.hpp"
#include "compiler_cxt.hpp"
#include "ast.hpp"
#include "parser.hpp"

#include <filesystem>
#include <unordered_map>
#include <vector>

class SemanticAnalyzer {
public:
    SymbolsTable symbols_table;
    SemanticConfigLoader config_loader;

    CompilerCxt& cxt;
    Parser& parser;
    std::filesystem::path& parser_config;

    std::unordered_map<std::string, std::string> type_translations;

    bool permit_global_overshadowing = true;

    std::unordered_map<std::string, std::vector<std::string>> stmt_captures = {
        {"declaration stmt", {"type", "var name"}},
        {"if stmt", {"cond"}},
        {"while stmt", {"cond"}}
    };

    void run(std::vector<ASTNode>& input);

    SemanticAnalyzer(std::filesystem::path file, std::filesystem::path Parser_config, Parser &parser, CompilerCxt &Cxt);

    void check_capture(std::unordered_set<std::string> &captures, std::string &capture, std::string &stmt);
    void check_capture(std::unordered_set<std::string> &captures, std::string &&capture, std::string &stmt);

    void validate_parser_grammar();

    std::unique_ptr<SemanticAst::Statement> SemanticAnalyzer::analyze_stmt(const ASTNode& node);

    std::unique_ptr<SemanticAst::Expression> SemanticAnalyzer::analyze_expr(const ASTNode& node);

    std::unique_ptr<SemanticAst::VariableDeclaration>
    analyze_variable_declaration(const ASTNode& node);

    std::unique_ptr<SemanticAst::FunctionDefinition>
    analyze_function_definition(const ASTNode& node);

    std::unique_ptr<SemanticAst::IfStatement>
    analyze_if_statement(const ASTNode& node);
};