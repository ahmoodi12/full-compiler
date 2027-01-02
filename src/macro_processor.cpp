#include "macro_processor.hpp"

void MacroProcessor::find_start_toks() {
    for (auto& rule : macro_parser.grammar_rules) {
    if (rule.pattern.empty()) {
        utils::error("the macro rule '" + rule.statement + "' can't have a empty pattern.", cxt);
    }

    if (rule.pattern[0].rule) {
        start_tokens.emplace(rule.pattern[0].rule->pattern[0].label);
    } else {
        start_tokens.emplace(rule.pattern[0].label);
    }
}
}

MacroProcessor::MacroProcessor(CompilerCxt& Cxt, Lexer& lex, std::filesystem::path file, std::filesystem::path pratt_file = "")
 : cxt(Cxt), lexer(lex), pratt_parser(Cxt, pos, lex), macro_parser(Cxt, lex), json_validator(Cxt, json_schema) {
    ordered_json data = load_and_validate_json<ordered_json>(cxt, file, json_validator);

    auto old = cxt.current_file;
    cxt.current_file = &file;

    macro_parser.load_json(data.at("macros"));
    if (pratt_file.empty()) {
        pratt_parser.load_json(data.at("macros"));
    } else {
        ordered_json pratt_data = load_and_validate_json<ordered_json>(cxt, pratt_file, pratt_parser.json_validator);
        pratt_parser.load_json(pratt_data);
    }

    find_start_toks();

    for (auto& [stmt, val] : data.at("macros").at("properties").items()) {
        auto& types = val.at("types");

        // include macro processing
        if (types.is_array() && std::find(types.begin(), types.end(), "include") != types.end()) {
            include_macro.statement_rule = macro_parser.find_rule(stmt);
            if (!include_macro.statement_rule) {
                utils::error("unknown macro statement rule: " + stmt, cxt);
            }
            if (!val.contains("filename")) {
                utils::error("the macro statement rule '" + stmt + "' must have a 'filename' property.", cxt);
            }
            include_macro.filename_capture = val.at("filename").get<std::string>();
            
            if (val.contains("path wrapper")) {
                auto& wrapper = val.at("path wrapper");
                if (wrapper.is_array() && wrapper.size() == 2) {
                    include_macro.path_wrapper[0] = wrapper[0].get<std::string>();
                    include_macro.path_wrapper[1] = wrapper[1].get<std::string>();
                }
            }
        }
    
        // define macro processing
        if (types.is_array() && std::find(types.begin(), types.end(), "define") != types.end()) {
            define_macro.statement_rule = macro_parser.find_rule(stmt);
            if (!define_macro.statement_rule) {
                utils::error("unknown macro statement rule: " + stmt, cxt);
            }
            if (!val.contains("name capture")) {
                utils::error("the macro statement rule '" + stmt + "' must have a 'name capture' property.", cxt);
            }
            if (!val.contains("value capture")) {
                utils::error("the macro statement rule '" + stmt + "' must have a 'value capture' property.", cxt);
            }
            define_macro.name_capture = val.at("name capture").get<std::string>();
            define_macro.value_capture = val.at("value capture").get<std::string>();
        }
    }

    cxt.current_file = old;
}

std::unordered_set<std::filesystem::path> include_stack;
std::vector<Token> MacroProcessor::run(std::vector<Token>* input) {
    tokens = input;
    std::vector<Token> output;

    auto macros = macro_parser.get_matches(tokens, &start_tokens);
    
    size_t cursor = 0;
    for (auto& macro : macros) {
        if (macro.start_pos > 0) {
            output.insert(output.end(),
            input->begin() + cursor,
            input->begin() + macro.start_pos);
        }
        
        // include macro processing
        if (include_macro.statement_rule && macro.statement == include_macro.statement_rule->statement) {
            std::string filename = macro.captures[include_macro.filename_capture]->token.data;
            
            const auto& prefix = include_macro.path_wrapper[0];
            const auto& suffix = include_macro.path_wrapper[1];
            
            if (prefix.size() > 0 && suffix.size() > 0
                && filename.starts_with(prefix)
                && filename.ends_with(suffix)) {
                filename = filename.substr(1, filename.size() - 2);
            }

            std::filesystem::path include_path = cxt.current_file->parent_path() / std::filesystem::path(filename);
            include_path.make_preferred();
            
            if (!std::filesystem::exists(include_path)) {
                utils::error(ErrorInfo{"the included file '" + include_path.string() + "' does not exist", macro.captures[include_macro.filename_capture]->token.loc}, cxt);
            }

            if (include_stack.contains(include_path)) {
                utils::error(ErrorInfo{"the included file '" + include_path.string() + "' is already in the included from some other file, this is likely a circular include.", macro.captures[include_macro.filename_capture]->token.loc}, cxt);
            }

            include_stack.insert(include_path);

            auto old = cxt.current_file;
            cxt.program_files.push_back(include_path);
            cxt.current_file = &cxt.program_files.back();
            
            std::vector<Token> include_tokens = lexer.run(utils::read_file(include_path, cxt));
            include_tokens = run(&include_tokens);

            output.insert(
                output.end(),
                include_tokens.begin(),
                include_tokens.end()
            );
            
            cxt.current_file = old;
            include_stack.erase(include_path);
        }

        // define macro processing
        if (define_macro.statement_rule && macro.statement == define_macro.statement_rule->statement) {}
        cursor = macro.start_pos + macro.size;
    }
    
    // Copy everything after the last macro.
    output.insert(output.end(),
        input->begin() + cursor,
        input->end());

    return output;
}