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
        SemanticAst::BinaryExpression expr{&node};
        expr.lhs = analyze_expr(*node.children[0]);
        expr.rhs = analyze_expr(*node.children[1]);

        expr.op = node.token;

        if (expr.lhs->resolved_type != expr.rhs->resolved_type) {
            utils::error(ErrorInfo{"type mismatch, got '" + expr.lhs->resolved_type + "' and '" + expr.rhs->resolved_type + "'", node.token.loc}, cxt);
        }
        expr.resolved_type = expr.lhs->resolved_type;
        return std::make_unique<SemanticAst::BinaryExpression>(expr);
    }

    if (PrattParser::has(node.expr_kind, PrattParser::Prefix)) {
        SemanticAst::UnaryExpression expr{&node};

        expr.operand = analyze_expr(*node.children[0]);
        
        expr.op = node.token;
        return std::make_unique<SemanticAst::UnaryExpression>(expr);
    }

    if (PrattParser::has(node.expr_kind, PrattParser::Postfix)) {
        SemanticAst::UnaryExpression expr{&node};

        expr.operand = analyze_expr(*node.children[0]);
        expr.postfix = true;
        expr.op = node.token;
        return std::make_unique<SemanticAst::UnaryExpression>(expr);
    }

    if (PrattParser::has(node.expr_kind, PrattParser::Value)) {
        if (!type_descriptions.contains(node.token.label)) {
            utils::error({"unknown type", node.token.loc, {ErrorInfo{"it is not defined as a valid type in the semantic config json"}}}, cxt);
        }

        if (type_descriptions[node.token.label].type == "variable") {
            SemanticAst::VariableExpression value{&node};

            SymbolsTable::Symbol* symbol = symbols_table.find_symbol(node.token.data);
            if (!symbol) {
                utils::error(ErrorInfo{"undeclared symbol '" + node.token.data + "'.", node.token.loc}, cxt);
            }

            value.symbol = symbol;
            value.resolved_type = symbol->type;
            return std::make_unique<SemanticAst::VariableExpression>(value);
        } 

        SemanticAst::LiteralExpression value{&node};
        if (type_descriptions[node.token.label].type == "float") {
            std::optional<double> val = utils::parse_double(node.token.data);
            if (!val.has_value()) {
                utils::error(ErrorInfo{"failed to parse floating point number '" + node.token.data  + "'.",  node.token.loc}, cxt);
            }
            value.float_conversion = val;
            value.resolved_type = type_descriptions[node.token.label].type_name;
            return std::make_unique<SemanticAst::LiteralExpression>(value);
        }
        if (type_descriptions[node.token.label].type == "int") {
            std::optional<int64_t> val = utils::parse_int64(node.token.data, 10);
            if (!val.has_value()) {
                utils::error(ErrorInfo{"failed to parse integer '" + node.token.data  + "'.",  node.token.loc}, cxt);
            }
            value.int_conversion = val;
            value.resolved_type = type_descriptions[node.token.label].type_name;
            return std::make_unique<SemanticAst::LiteralExpression>(value);
        }
    }
    return nullptr; // Replace with an appropriate compiler error.
}

std::unique_ptr<SemanticAst::Statement> 
SemanticAnalyzer::analyze_stmt(const ASTNode& node) {
    if (node.token.label == "declaration stmt") {
        return analyze_variable_declaration(node);
    }

    if (node.token.label == "function stmt") {
        return analyze_function_definition(node);
    }

    if (node.token.label == "if stmt") {
        return analyze_if_statement(node);
    }

    if (node.token.label == "expression") {
        auto expression = analyze_expr(node);
        if (expression == nullptr) {
            return nullptr;
        }

        SemanticAst::ExprStmt expr_stmt{&node};
        expr_stmt.expr = std::move(expression);
        return std::make_unique<SemanticAst::ExprStmt>(std::move(expr_stmt));
    }

    return nullptr; // Replace with an appropriate compiler error.
}

void SemanticAnalyzer::run(std::vector<ASTNode>& input) {
    for (auto& node : input) {
        analyze_stmt(node);
    }
}
