#include "semantic_ast.hpp"
#include "semantic_analyzer.hpp"
#include "semantic_config_loader.hpp"
#include "symbols_table.hpp"
#include "utils.hpp"
#include "error_info.hpp"


SemanticAnalyzer::SemanticAnalyzer(
    std::filesystem::path file,
    std::filesystem::path Parser_config, 
    Parser &parser, 
    CompilerCxt &Cxt) 
    : cxt(Cxt), parser(parser), parser_config(Parser_config), config_loader(cxt) {
        config_loader.load(this, file);
    }


void SemanticAnalyzer::check_capture(std::unordered_set<std::string>& captures, std::string& capture, std::string& stmt) {
    if (!captures.contains(capture)) {
        utils::error(ErrorInfo{stmt + " needs to have a '" + capture + "' capture.", {&parser_config}}, cxt);
    }
}

void SemanticAnalyzer::validate_parser_grammar() {
    std::vector<const std::string*> found_stmts;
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
            if (rule.statement == stmt){
                for (auto& capture : required_captures) {
                    check_capture(captures, capture, (std::string&)stmt);
                }
                found_stmts.push_back(&stmt);
            }
        }
    }
    
    if (stmt_captures.size() > found_stmts.size()) {
        for (auto& [stmt, required_captures] : stmt_captures) {
            if (std::find(stmt_captures.begin(), stmt_captures.end(), stmt) == stmt_captures.end()) {
                utils::error(ErrorInfo{"couldn't find '" + stmt + "' statement in the parser grammar config", ErrorLocation{&parser_config}}, cxt);
            }
        }
    }
}   


std::unique_ptr<SemanticAst::VariableDeclaration>
SemanticAnalyzer::analyze_variable_declaration(const ASTNode &node) {
    SymbolsTable::Symbol variable;

    variable.kind = SymbolsTable::Kind::Variable;
    variable.name = node.captures.at("var name")->token.label;
    variable.type = node.captures.at("type")->token.label;

    SemanticAst::VariableDeclaration decl{&node};
    decl.symbol = &symbols_table.add_symbol(variable);

    if (node.captures.contains("value")) {
        decl.initializer = analyze_expr(*node.captures.at("value"));
        decl.symbol->initialized = true;
    }
}

std::unique_ptr<SemanticAst::FunctionDefinition>
SemanticAnalyzer::analyze_function_definition(const ASTNode &node) {
    std::string& func_name = node.captures.at("func_name")->token.data;
    std::string& return_type = node.captures.at("return type")->token.data;

    SymbolsTable::Symbol* function_symbol = symbols_table.find_symbol(func_name, return_type, SymbolsTable::Kind::Function);
    if (function_symbol == nullptr) {
        SymbolsTable::Symbol func_symbol;
        func_symbol.name = func_name;
        func_symbol.type = return_type;
        func_symbol.initialized = true;

        function_symbol = &symbols_table.add_symbol(func_symbol);
    }

    SemanticAst::FunctionDefinition function{&node};
    function.symbol = function_symbol;

    // function scope
    symbols_table.create_scope();

    for (auto& child : node.children) {
        if (child->token.label == "#function arg") {
            function.parameters.push_back(analyze_variable_declaration(*child));
        } else if (child->token.label == "#block") {
            for (auto& stmt : child->children) {
                function.body.push_back(analyze_stmt(*stmt));
            }
        }
    }
}

std::unique_ptr<SemanticAst::IfStatement>
SemanticAnalyzer::analyze_if_statement(const ASTNode &node) {
    SemanticAst::IfStatement if_stmt{&node};

    if_stmt.condition = analyze_expr(*node.captures.at("condition"));
    
    for (auto& stmt : node.children[0]->children) {  // if block
        if_stmt.then_branch.push_back(analyze_stmt(*stmt));
    }
    if (node.captures.contains("else stmt")) {
        for (auto& stmt : node.captures.at("else stmt")->children[0]->children) {
            if_stmt.else_branch.push_back(analyze_stmt(*stmt));
        }
    }
}

std::unique_ptr<SemanticAst::Expression>
SemanticAnalyzer::analyze_expr(const ASTNode& node){
    if (!node.expr_kind) {
        return nullptr;   // shouldn't get this
    }

    if (PrattParser::has(node.expr_kind, PrattParser::Infix)) {
        auto expr = std::make_unique<SemanticAst::BinaryExpression>(&node);

        expr->lhs = analyze_expr(*node.children[0]);
        expr->rhs = analyze_expr(*node.children[1]);
        expr->op = node.token;

        if (expr->lhs->resolved_type != expr->rhs->resolved_type) {
            utils::error(ErrorInfo{
                "type mismatch, got '" + expr->lhs->resolved_type +
                "' and '" + expr->rhs->resolved_type + "'",
                node.token.loc
            }, cxt);
        }

        expr->resolved_type = expr->lhs->resolved_type;
        return expr;
    }

    if (PrattParser::has(node.expr_kind, PrattParser::Prefix) ||
        PrattParser::has(node.expr_kind, PrattParser::Postfix)) {

        auto expr = std::make_unique<SemanticAst::UnaryExpression>(&node);

        expr->operand = analyze_expr(*node.children[0]);
        expr->op = node.token;
        expr->postfix = PrattParser::has(node.expr_kind, PrattParser::Postfix);

        expr->resolved_type = expr->operand->resolved_type;

        return expr;
    }

    if (PrattParser::has(node.expr_kind, PrattParser::Value)) {
        auto it = type_descriptions.find(node.token.label);

        if (it == type_descriptions.end()) {
            utils::error({
                "unknown type",
                node.token.loc,
                {ErrorInfo{"it is not defined as a valid type in the semantic config json"}}
            }, cxt);
        }

        const auto& type = it->second;

        if (type.compiler_type == "variable") {
            auto expr = std::make_unique<SemanticAst::VariableExpression>(&node);

            expr->symbol = symbols_table.find_symbol(node.token.data);

            if (!expr->symbol) {
                utils::error(ErrorInfo{
                    "undeclared symbol '" + node.token.data + "'.",
                    node.token.loc
                }, cxt);
            }

            expr->resolved_type = expr->symbol->type;
            return expr;
        }

        auto expr = std::make_unique<SemanticAst::LiteralExpression>(&node);

        if (type.compiler_type == "float") {
            auto val = utils::parse_double(node.token.data);

            if (!val.has_value()) {
                utils::error(ErrorInfo{
                    "failed to parse floating point number '" + node.token.data + "'.",
                    node.token.loc
                }, cxt);
            }

            expr->float_conversion = val;
        }
        else if (type.compiler_type == "int") {
            auto val = utils::parse_int64(node.token.data, 10);

            if (!val.has_value()) {
                utils::error(ErrorInfo{
                    "failed to parse integer '" + node.token.data + "'.",
                    node.token.loc
                }, cxt);
            }

            expr->int_conversion = val;
        }
        else {
            return nullptr; // Handle unsupported literal kinds.
        }

        expr->resolved_type = type.langauge_type_name;
        return expr;
    }
    return nullptr; // Replace with an appropriate compiler error.
}

std::unique_ptr<SemanticAst::Statement>
SemanticAnalyzer::analyze_stmt(const ASTNode& node) {
    // Handle expressions separately for now.
    if (node.token.label == "expression") {
        auto expression = analyze_expr(node);

        SemanticAst::ExprStmt expr_stmt{&node};
        expr_stmt.expr = std::make_unique<SemanticAst::Expression>(std::move(expression));

        return std::make_unique<SemanticAst::Statement>(std::move(expr_stmt));
    }

    auto it = statement_analyzers.find(node.token.label);

    if (it == statement_analyzers.end()) {
        utils::error(ErrorInfo{"unknown statement " + node.token.label + ".", node.token.loc}, cxt);
    }

    return it->second(node);
}

void SemanticAnalyzer::run(std::vector<ASTNode>& input) {
    for (auto& node : input) {
        analyze_stmt(node);
    }
}
