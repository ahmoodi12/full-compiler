#include "semantic_ast.hpp"
#include "semantic_analyzer.hpp"
#include "semantic_config_loader.hpp"
#include "symbols_table.hpp"
#include "utils.hpp"
#include "error_info.hpp"

SemanticAnalyzer::~SemanticAnalyzer() noexcept = default;

SemanticAnalyzer::SemanticAnalyzer(
    std::filesystem::path file,
    std::filesystem::path&& Parser_config, 
    Parser &parser, 
    CompilerCxt &Cxt) 
    : compiler_cxt(Cxt), parser(parser), parser_config(Parser_config) {
        config_loader = std::make_unique<SemanticConfigLoader>(compiler_cxt);
        config_loader->load(this, file);
        validate_parser_statements(parser.grammar_rules, stmt_captures);
        validate_parser_statements(parser.variable_sub_statements, var_stmt_captures);
    }


void SemanticAnalyzer::check_capture(std::unordered_set<std::string>& captures, const std::string& capture, const std::string& stmt) {
    if (!captures.contains(capture)) {
        utils::error(ErrorInfo{"'" + stmt + "' needs to have a '" + capture + "' capture.", ErrorLocation{&parser_config}}, compiler_cxt);
    }
}

void SemanticAnalyzer::validate_parser_statements(std::vector<Parser::Rule>& rules, const std::unordered_map<std::string, std::vector<std::string>> stmt_captures) {
    std::unordered_set<const std::string*> valid_stmts;
    for (auto& rule : rules) {
        std::unordered_set<std::string> found_captures;
        for (auto& node : rule.pattern){
            if (node.rule) {
                for (auto& var_node : node.rule->pattern) {
                    if (var_node.capture_name != "") {
                        found_captures.emplace(var_node.capture_name);
                    }
                }
            }
            if (node.capture_name != "") {
                found_captures.emplace(node.capture_name);
            }
        }
        
        if (stmt_captures.contains(rule.statement)){
            for (auto& capture : stmt_captures.at(rule.statement)) {
                check_capture(found_captures, capture, rule.statement);
            }
            valid_stmts.emplace(&rule.statement);
        }
    }
    
    if (stmt_captures.size() > valid_stmts.size()) {
        for (auto& [stmt, required_captures] : stmt_captures) {
            if (std::find(valid_stmts.begin(), valid_stmts.end(), &stmt) == valid_stmts.end()) {
                utils::error(ErrorInfo{"couldn't find '" + stmt + "' statement in the parser grammar config", ErrorLocation{&parser_config}}, compiler_cxt, true, false);
            }
        }
    }
}   


std::unique_ptr<SemanticAst::Statement>
SemanticAnalyzer::analyze_variable_declaration(const ASTNode &node, AnalysisContext* cxt) {
    SymbolsTable::Symbol variable{node.token.loc};

    variable.name = node.captures.at("var name")->token.data;

    if (symbols_table.is_declared(variable.name)) {
        utils::error(ErrorInfo{"trying to re-declare the symbol '" + variable.name + "'.", node.token.loc}, compiler_cxt);
    }

    auto& type = node.captures.at("type");
    variable.kind = SymbolsTable::Kind::Variable;
    variable.type = type->captures.at("base type")->token.data;
    if (type->captures.contains("pointers")) {
        variable.ptr_depth = type->captures.at("pointers")->children.size();
    }

    std::unique_ptr<SemanticAst::Statement> decl = std::make_unique<SemanticAst::Statement>(SemanticAst::Kind::VariableDeclaration, &node);
    decl->symbol = &symbols_table.add_symbol(variable);
    decl->symbol->source = decl.get();

    if (node.captures.contains("value")) {
        decl->initializer = analyze_expr(*node.captures.at("value"), cxt);
        decl->symbol->initialized = true;
    }
    return std::move(decl);
}

std::unique_ptr<SemanticAst::Statement>
SemanticAnalyzer::analyze_assignment(const ASTNode &node, AnalysisContext* cxt) {
    auto* assigned_var = symbols_table.find_symbol(node.captures.at("assigned var")->token.data);
    if (!assigned_var) {
        utils::error(ErrorInfo{
            "undeclared symbol '" + node.token.data + "'.",
            node.token.loc
        }, compiler_cxt);
    }
    
    auto value = analyze_expr(*node.captures.at("value"), cxt);

    if (value->resolved_type != assigned_var->type) {
        utils::error(ErrorInfo{
            "assignment has a type mismatch, " + node.token.data + "' has the type '" + assigned_var->type + "' and the value expression has the resolved type '" + value->resolved_type + "'",
            node.token.loc, {{"'" + node.token.data + "' is defined here."}}
        }, compiler_cxt);
    }

    SemanticAst::Statement stmt{SemanticAst::Kind::Assignment, &node};
    stmt.assigned_var = assigned_var;
    stmt.value_expr = std::move(value);

    return std::make_unique<SemanticAst::Statement>(std::move(stmt));
}

std::unique_ptr<SemanticAst::Statement>
SemanticAnalyzer::analyze_function_definition(const ASTNode &node, AnalysisContext* cxt) {
    std::string& func_name = node.captures.at("func name")->token.data;
    std::string& return_type = node.captures.at("return type")->token.data;

    SymbolsTable::Symbol* function_symbol = symbols_table.find_symbol(func_name, return_type, SymbolsTable::Kind::Function);
    if (function_symbol == nullptr) {
        SymbolsTable::Symbol func_symbol{node.token.loc};
        func_symbol.name = func_name;
        func_symbol.type = return_type;
        function_symbol = &symbols_table.add_symbol(func_symbol);
    }
    else if (function_symbol->initialized) {
        utils::error(ErrorInfo{"the function '" + function_symbol->name + "' can't be redefined", node.token.loc, {{"'" + function_symbol->name + "' is defined here.", function_symbol->loc}}}, compiler_cxt);
    }

    std::unique_ptr<SemanticAst::Statement> function = std::make_unique<SemanticAst::Statement>(SemanticAst::Kind::FunctionDefinition, &node);

    function_symbol->initialized = true;
    function_symbol->source = function.get();
    function->symbol = function_symbol;

    // function scope
    symbols_table.create_scope();

    AnalysisContext func_cxt;
    func_cxt.current_function = function->symbol;

    for (auto& child : node.children) {
        if (child->token.label == "#function arg") {
            function->parameters.push_back(analyze_variable_declaration(*child, cxt));
        } else if (child->token.label == "#block") {
            for (auto& stmt : child->children) {
                function->body.push_back(analyze_stmt(*stmt, &func_cxt));
            }
        }
    }

    return function;
}

std::unique_ptr<SemanticAst::Statement>
SemanticAnalyzer::analyze_if_statement(const ASTNode &node, AnalysisContext* cxt) {
    SemanticAst::Statement if_stmt{SemanticAst::Kind::IfStatement, &node};

    if_stmt.condition = analyze_expr(*node.captures.at("condition"), cxt);
    
    // if scope
    symbols_table.create_scope();
    for (auto& stmt : node.children[0]->children) {  // if block
        if_stmt.body.push_back(analyze_stmt(*stmt, cxt));
    }

    symbols_table.pop_scope();

    if (node.captures.contains("else stmt")) {
        // else scope
        symbols_table.create_scope();
        for (auto& stmt : node.captures.at("else stmt")->children) {
            if_stmt.else_branch.push_back(analyze_stmt(*stmt, cxt));
        }
        symbols_table.pop_scope();
    }

    return std::make_unique<SemanticAst::Statement>(std::move(if_stmt));
}

std::unique_ptr<SemanticAst::Statement>
SemanticAnalyzer::analyze_while_statement(const ASTNode &node, AnalysisContext* cxt) {
    SemanticAst::Statement while_stmt{SemanticAst::Kind::WhileStatement, &node};

    cxt->loop_depth++;

    while_stmt.condition = analyze_expr(*node.captures.at("condition"), cxt);
    
    symbols_table.create_scope();
    for (auto& stmt : node.children[0]->children) { 
        while_stmt.body.push_back(analyze_stmt(*stmt, cxt));
    }
    symbols_table.pop_scope();

    return std::make_unique<SemanticAst::Statement>(std::move(while_stmt));
}

std::unique_ptr<SemanticAst::Statement> SemanticAnalyzer::analyze_scope(const ASTNode &node, AnalysisContext *cxt){
    SemanticAst::Statement scope{SemanticAst::Kind::Scope, &node};

    symbols_table.create_scope();
    for (auto& stmt : node.children[0]->children) { 
        scope.body.push_back(analyze_stmt(*stmt, cxt));
    }
    symbols_table.pop_scope();

    return std::make_unique<SemanticAst::Statement>(std::move(scope));
}

std::unique_ptr<SemanticAst::Statement>
SemanticAnalyzer::analyze_return_statement(const ASTNode& node, AnalysisContext* cxt) {
    if (!cxt->is_in_function()) {
        utils::error(ErrorInfo{
            "return statement outside of function.",
            node.token.loc
        }, compiler_cxt);
    }

    std::unique_ptr<SemanticAst::Expression> value = nullptr;
    if (!node.children.empty()) {
        value = analyze_expr(*node.children[0], cxt);
    }
    // check return value for being none/void
    if (!value) {
        value = std::make_unique<SemanticAst::Expression>(SemanticAst::Kind::Void, &node);
    }

    if (value->resolved_type != cxt->current_function->type) {
        utils::error(ErrorInfo{
            "return type mismatch.",
            node.token.loc, {ErrorInfo{"function should return '" + cxt->current_function->type + "'.", node.token.loc}}
        }, compiler_cxt);
    }

    SemanticAst::Statement stmt{SemanticAst::Kind::ReturnStatement, &node};
    stmt.value = std::move(value);

    return std::make_unique<SemanticAst::Statement>(std::move(stmt));
}

std::unique_ptr<SemanticAst::Statement> SemanticAnalyzer::analyze_break_statement(const ASTNode &node, AnalysisContext *cxt) {
    if (!cxt->is_in_loop()) {
        utils::error(ErrorInfo{"trying to break outside a loop.", node.token.loc}, compiler_cxt);
    }
    return std::make_unique<SemanticAst::Statement>(SemanticAst::Statement{SemanticAst::Kind::BreakStmt, &node});
}

std::unique_ptr<SemanticAst::Statement> SemanticAnalyzer::analyze_continue_statement(const ASTNode &node, AnalysisContext *cxt) {
    if (!cxt->is_in_loop()) {
        utils::error(ErrorInfo{"trying to continue outside a loop.", node.token.loc}, compiler_cxt);
    }
    return std::make_unique<SemanticAst::Statement>(SemanticAst::Statement{SemanticAst::Kind::ContinueStmt, &node});
}

std::unique_ptr<SemanticAst::Expression>
SemanticAnalyzer::analyze_expr(const ASTNode& node, AnalysisContext* cxt){
    if (PrattParser::has(node.expr_kind, PrattParser::Infix)) {
        auto expr = SemanticAst::Expression{SemanticAst::Kind::BinaryExpression, &node};

        expr.lhs = analyze_expr(*node.children[0], cxt);
        expr.rhs = analyze_expr(*node.children[1], cxt);
        expr.op = node.token;

        if (expr.lhs->resolved_type != expr.rhs->resolved_type) {
            utils::error(ErrorInfo{
                "type mismatch, got '" + expr.lhs->resolved_type +
                "' and '" + expr.rhs->resolved_type + "'",
                node.token.loc
            }, compiler_cxt);
        }

        expr.resolved_type = expr.lhs->resolved_type;
        return std::make_unique<SemanticAst::Expression>(std::move(expr));
    }

    if (PrattParser::has(node.expr_kind, PrattParser::Prefix) ||
        PrattParser::has(node.expr_kind, PrattParser::Postfix)) {

        auto expr = SemanticAst::Expression{SemanticAst::Kind::UnaryExpression, &node};

        expr.postfix = PrattParser::has(node.expr_kind, PrattParser::Postfix);
        expr.operand = analyze_expr(*node.children[0], cxt);
        expr.op = node.token;

        expr.resolved_type = expr.operand->resolved_type;

        return std::make_unique<SemanticAst::Expression>(std::move(expr));
    }   

    if (PrattParser::has(node.expr_kind, PrattParser::FuncCall)) {
        auto expr = SemanticAst::Expression{SemanticAst::Kind::FunctionCall, &node};

        auto func_symbol = symbols_table.find_symbol(node.token.data);
        if (!func_symbol) {
            utils::error({"the function '" + node.token.data + "' wasn't found.", node.token.loc}, compiler_cxt);
        }

        expr.function = func_symbol->source;
        expr.resolved_type = func_symbol->type;

        for (int i = 0; i < node.children.size(); i++) {
            auto call_arg = analyze_expr(*node.children[i], cxt);
            auto& defined_arg = func_symbol->source->parameters[i];
            if (call_arg->resolved_type != defined_arg->symbol->type) {
                utils::error(ErrorInfo{"type mismatch when calling the '" + func_symbol->name + "'.", call_arg->source->token.loc, 
                            {ErrorInfo{"the function expects '" + defined_arg->symbol->type + "' as argument " + std::to_string(i + 1) + ".", defined_arg->source->token.loc}}}, compiler_cxt);
            }
            expr.arguments.push_back(std::move(call_arg)); 
        } 
        return std::make_unique<SemanticAst::Expression>(std::move(expr));
    }

    if (PrattParser::has(node.expr_kind, PrattParser::Value)) {
        auto it = type_descriptions.find(node.token.label);

        if (it == type_descriptions.end()) {
            utils::error({
                "unknown type '" + node.token.label + "'.",
                node.token.loc,
                {ErrorInfo{"it is not defined as a valid type in the semantic config json", {}}}
            }, compiler_cxt);
        }

        const auto& type = it->second;
        SemanticAst::Expression expr{SemanticAst::Kind::None, &node};
        
        if (type.compiler_type == "variable") {
            expr.kind = SemanticAst::Kind::VariableExpression;

            expr.symbol = symbols_table.find_symbol(node.token.data);

            if (!expr.symbol) {
                utils::error(ErrorInfo{
                    "undeclared symbol '" + node.token.data + "'.",
                    node.token.loc
                }, compiler_cxt);
            }

            expr.resolved_type = expr.symbol->type;
            return std::make_unique<SemanticAst::Expression>(std::move(expr));
        }

        if (type.compiler_type == "float") {
            auto val = utils::parse_double(node.token.data);

            if (!val.has_value()) {
                utils::error(ErrorInfo{
                    "failed to parse floating point number '" + node.token.data + "'.",
                    node.token.loc
                }, compiler_cxt);
            }

            expr.kind = SemanticAst::Kind::FloatLiteral;
            expr.value = node.token;
            expr.float_conversion = val.value();
        }
        else if (type.compiler_type == "integer") {
            auto val = utils::parse_int64(node.token.data, 10);

            if (!val.has_value()) {
                utils::error(ErrorInfo{
                    "failed to parse integer '" + node.token.data + "'.",
                    node.token.loc
                }, compiler_cxt);
            }

            expr.kind = SemanticAst::Kind::IntLiteral;
            expr.value = node.token;
            expr.int_conversion = val.value();
        } 
        else if (type.compiler_type == "string") {
            if (!node.token.data.starts_with(type.quotes.first) || !node.token.data.ends_with(type.quotes.second)) {
                utils::error({"the string '" + node.token.data + "' is quoted improperly.", node.token.loc}, compiler_cxt);
            }
            expr.kind = SemanticAst::Kind::StringLiteral;
            expr.string_conversion = node.token.data.substr(1, node.token.data.size() - 2);

        } 
        else if (type.compiler_type == "char") {
            if (!node.token.data.starts_with(type.quotes.first) || !node.token.data.ends_with(type.quotes.second)) {
                utils::error({"the char '" + node.token.data + "' is quoted improperly.", node.token.loc}, compiler_cxt);
            }
            std::string chr = node.token.data.substr(1, node.token.data.size() - 2);
            if (chr.size() > 1) {
                utils::error({"char can't be longer than one character.", node.token.loc}, compiler_cxt);
            }

            expr.kind = SemanticAst::Kind::CharLiteral;

            expr.char_conversion = chr.size() == 0 ? 0 : (char)chr[0];

        } 
        else {
            utils::error(ErrorInfo{"unsupported literal kind '" + node.token.label, node.token.loc}, compiler_cxt);    // Handle unsupported literal kinds.
        }

        expr.resolved_type = type.langauge_type_name;
        return std::make_unique<SemanticAst::Expression>(std::move(expr));
    }
    
    utils::error(ErrorInfo{"unknown expression.", node.token.loc}, compiler_cxt);
    __builtin_unreachable();
}

std::unique_ptr<SemanticAst::Statement>
SemanticAnalyzer::analyze_stmt(const ASTNode& node, AnalysisContext* cxt) {
    // Handle expressions separately for now.
    if (node.token.label == "expression") {
        auto expression = analyze_expr(*node.children[0], cxt);

        SemanticAst::Statement expr_stmt{SemanticAst::Kind::ExprStmt, &node};
        expr_stmt.expr = std::move(expression);

        return std::make_unique<SemanticAst::Statement>(std::move(expr_stmt));
    }

    auto it = statement_analyzers.find(node.token.label);

    if (it == statement_analyzers.end()) {
        utils::error(ErrorInfo{"unknown statement '" + node.token.label + "'.", node.token.loc}, compiler_cxt);
    }

    return it->second(node, cxt);
}

std::vector<std::unique_ptr<SemanticAst::Statement>> SemanticAnalyzer::run(std::vector<ASTNode>& input) {
    std::vector<std::unique_ptr<SemanticAst::Statement>> output;
    for (auto& node : input) {
        AnalysisContext cxt;
        output.push_back(analyze_stmt(node, &cxt));
    }

    return output;
}
