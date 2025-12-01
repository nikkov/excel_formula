#pragma once
#include <tao/pegtl.hpp>
#include <tao/pegtl/contrib/parse_tree.hpp>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace pegtl = tao::pegtl;

// Excel Formula Grammar
namespace excel {
    using namespace pegtl;

    // Whitespace
    struct ws : star<space> {};

    // Numbers (integer, floating point, and scientific notation)
    struct sign : opt<one<'+', '-'>> {};
    struct digits : plus<digit> {};
    struct exponent : seq<one<'e', 'E'>, sign, digits> {};
    struct number : seq<sign, digits, opt<one<'.'>, digits>, opt<exponent>> {};

    // String literals
    struct string_char : sor<
        seq<one<'"'>, one<'"'>>,  // escaped quote
        not_one<'"'>
    > {
    };
    struct string_content : star<string_char> {};
    struct string_literal : seq<one<'"'>, string_content, one<'"'>> {};

    // UTF-8 support - using escape sequences
    struct utf8_cont : range<'\x80', '\xBF'> {};
    struct utf8_2 : seq<range<'\xC0', '\xDF'>, utf8_cont> {};
    struct utf8_3 : seq<range<'\xE0', '\xEF'>, utf8_cont, utf8_cont> {};
    struct utf8_4 : seq<range<'\xF0', '\xF7'>, utf8_cont, utf8_cont, utf8_cont> {};
    struct utf8_char : sor<utf8_4, utf8_3, utf8_2, range<'\x01', '\x7F'>> {};
    struct utf8_nonascii : sor<utf8_4, utf8_3, utf8_2> {};

    // Simple identifiers (for table names, column names in structured refs)
    // Don't include dots here - we'll handle them separately
    struct simple_id_first : sor<alpha, one<'_'>, utf8_nonascii> {};
    struct simple_id_char : sor<alnum, one<'_'>, utf8_nonascii> {};
    struct simple_identifier : seq<simple_id_first, star<simple_id_char>> {};

    // Named range identifiers (can include dots for backwards compatibility)
    struct id_first_char : sor<alpha, one<'_'>, utf8_nonascii> {};
    struct id_char : sor<alnum, one<'_', '.'>, utf8_nonascii> {};

    // Worksheet names with UTF-8 support
    struct simple_sheet_char : sor<alnum, one<'_'>, utf8_nonascii> {};
    struct simple_sheet_name : plus<simple_sheet_char> {};

    struct quoted_sheet_char : sor<
        seq<one<'\''>, one<'\''>>,
        not_one<'\''>
    > {
    };
    struct quoted_sheet_content : star<quoted_sheet_char> {};
    struct quoted_sheet_name : seq<one<'\''>, quoted_sheet_content, one<'\''>> {};

    struct workbook_name : seq<one<'['>, plus<not_one<']'>>, one<']'>> {};
    struct sheet_name : sor<quoted_sheet_name, simple_sheet_name> {};
    struct sheet_reference : seq<opt<workbook_name>, sheet_name, one<'!'>> {};

    // Cell references
    struct dollar : one<'$'> {};
    struct column_letter : upper {};
    struct column : plus<column_letter> {};
    struct row : digits {};
    struct cell_address : seq<opt<dollar>, column, opt<dollar>, row> {};
    struct cell_ref : seq<opt<sheet_reference>, cell_address> {};

    // Range (e.g., A1:B10, Sheet1!A1:B10)
    struct colon : one<':'> {};
    struct range : seq<
        cell_ref,
        colon,
        sor<cell_ref, cell_address>
    > {
    };

    // Forward declarations
    struct expression;

    // Named range with optional sheet reference
    struct named_range_name : seq<id_first_char, star<id_char>> {};
    struct named_range : sor<
        seq<sheet_reference, named_range_name>,  // Sheet1!NamedRange or 'Лист1'!Продажи
        named_range_name                          // Just NamedRange or Продажи
    > {
    };

    // Structured reference (table notation): Table.Column or Table[Column]
    struct dot : one<'.'> {};
    struct open_bracket : one<'['> {};
    struct close_bracket : one<']'> {};
    struct structured_ref_dot : seq<
        simple_identifier,
        dot,
        simple_identifier
    > {
    };
    struct structured_ref_bracket : seq<
        simple_identifier,
        open_bracket,
        simple_identifier,
        close_bracket
    > {
    };
    struct structured_reference : sor<
        structured_ref_bracket,
        structured_ref_dot
    > {
    };

    // Function arguments
    struct comma : one<','> {};
    struct arg_separator : seq<ws, comma, ws> {};
    struct next_argument : seq<arg_separator, opt<expression>> {};
    struct argument_list : seq<expression, star<next_argument>> {};

    // Function call
    struct function_name : seq<id_first_char, star<id_char>> {};
    struct open_paren : one<'('> {};
    struct close_paren : one<')'> {};
    struct function_call : seq<
        function_name,
        ws,
        open_paren,
        ws,
        opt<argument_list>,
        ws,
        close_paren
    > {
    };

    // Parenthesized expression
    struct paren_expr : seq<open_paren, ws, expression, ws, close_paren> {};

    // Primary expressions
    // Order is CRITICAL for correct parsing
    struct primary : sor<
        function_call,           // Before named_range (both start with identifier, function has '(')
        paren_expr,              // Expressions in parentheses
        string_literal,          // String constants
        range,                   // Before cell_ref (A1:B2 vs A1)
        structured_reference,    // Before cell_ref (Q1.Sales vs Q1 as cell)
        cell_ref,                // After structured_reference
        named_range,             // Named ranges (can have sheet refs)
        number                   // Numeric constants
    > {
    };

    // Postfix percent operator (highest precedence)
    struct percent_op : one<'%'> {};
    struct postfix_expr : seq<primary, opt<percent_op>> {};

    // Unary operators
    struct unary_minus_op : one<'-'> {};
    struct unary_plus_op : one<'+'> {};
    struct unary_minus : seq<unary_minus_op, ws, postfix_expr> {};
    struct unary_plus : seq<unary_plus_op, ws, postfix_expr> {};
    struct unary_expr : sor<unary_minus, unary_plus, postfix_expr> {};

    // Operators
    struct power_op : one<'^'> {};
    struct mult_op : one<'*'> {};
    struct div_op : one<'/'> {};
    struct add_op : one<'+'> {};
    struct sub_op : one<'-'> {};
    struct concat_op : one<'&'> {};
    struct eq_op : one<'='> {};
    struct neq_op : TAO_PEGTL_STRING("<>") {};
    struct lte_op : TAO_PEGTL_STRING("<=") {};
    struct gte_op : TAO_PEGTL_STRING(">=") {};
    struct lt_op : one<'<'> {};
    struct gt_op : one<'>'> {};

    // Binary expressions with precedence
    struct power_rhs : seq<ws, power_op, ws, unary_expr> {};
    struct power_expr : seq<unary_expr, star<power_rhs>> {};

    struct mult_div_op : sor<mult_op, div_op> {};
    struct mult_rhs : seq<ws, mult_div_op, ws, power_expr> {};
    struct mult_expr : seq<power_expr, star<mult_rhs>> {};

    struct add_sub_op : sor<add_op, sub_op> {};
    struct add_rhs : seq<ws, add_sub_op, ws, mult_expr> {};
    struct add_expr : seq<mult_expr, star<add_rhs>> {};

    struct concat_rhs : seq<ws, concat_op, ws, add_expr> {};
    struct concat_expr : seq<add_expr, star<concat_rhs>> {};

    struct compare_op : sor<lte_op, gte_op, neq_op, eq_op, lt_op, gt_op> {};
    struct compare_rhs : seq<ws, compare_op, ws, concat_expr> {};
    struct compare_expr : seq<concat_expr, star<compare_rhs>> {};

    struct expression : compare_expr {};

    // Complete formula
    struct formula : seq<opt<one<'='>>, ws, expression, ws, eof> {};
    struct grammar : must<formula> {};

    // Selector - only keep important nodes
    template<typename Rule>
    struct selector : std::false_type {};

    template<> struct selector<number> : std::true_type {};
    template<> struct selector<string_literal> : std::true_type {};
    template<> struct selector<cell_ref> : std::true_type {};
    template<> struct selector<range> : std::true_type {};
    template<> struct selector<function_call> : std::true_type {};
    template<> struct selector<function_name> : std::true_type {};
    template<> struct selector<named_range> : std::true_type {};
    template<> struct selector<structured_reference> : std::true_type {};
    template<> struct selector<simple_identifier> : std::true_type {};

    template<> struct selector<sheet_reference> : std::true_type {};
    template<> struct selector<sheet_name> : std::true_type {};
    template<> struct selector<workbook_name> : std::true_type {};
    template<> struct selector<simple_sheet_name> : std::true_type {};
    template<> struct selector<quoted_sheet_name> : std::true_type {};
    template<> struct selector<cell_address> : std::true_type {};

    template<> struct selector<power_op> : std::true_type {};
    template<> struct selector<mult_op> : std::true_type {};
    template<> struct selector<div_op> : std::true_type {};
    template<> struct selector<add_op> : std::true_type {};
    template<> struct selector<sub_op> : std::true_type {};
    template<> struct selector<concat_op> : std::true_type {};
    template<> struct selector<eq_op> : std::true_type {};
    template<> struct selector<neq_op> : std::true_type {};
    template<> struct selector<lt_op> : std::true_type {};
    template<> struct selector<gt_op> : std::true_type {};
    template<> struct selector<lte_op> : std::true_type {};
    template<> struct selector<gte_op> : std::true_type {};

    // Keep unary operators
    template<> struct selector<unary_minus> : std::true_type {};
    template<> struct selector<unary_plus> : std::true_type {};

    // Keep postfix percent operator
    template<> struct selector<percent_op> : std::true_type {};
    template<> struct selector<postfix_expr> : std::true_type {};

    template<> struct selector<paren_expr> : std::true_type {};

    template<> struct selector<power_expr> : std::true_type {};
    template<> struct selector<mult_expr> : std::true_type {};
    template<> struct selector<add_expr> : std::true_type {};
    template<> struct selector<concat_expr> : std::true_type {};
    template<> struct selector<compare_expr> : std::true_type {};

    template<> struct selector<argument_list> : std::true_type {};
    template<> struct selector<expression> : std::true_type {};
}

bool is_operator(const std::string& type) {
    return type.find("_op") != std::string::npos;
}

bool is_expr_container(const std::string& type) {
#ifdef _WIN32
    return type == "struct excel::expression" ||
        type == "struct excel::power_expr" ||
        type == "struct excel::mult_expr" ||
        type == "struct excel::add_expr" ||
        type == "struct excel::concat_expr" ||
        type == "struct excel::compare_expr";
#else
    return type == "excel::expression" ||
        type == "excel::power_expr" ||
        type == "excel::mult_expr" ||
        type == "excel::add_expr" ||
        type == "excel::concat_expr" ||
        type == "excel::compare_expr";
#endif
}

std::unique_ptr<pegtl::parse_tree::node> optimize_ast(std::unique_ptr<pegtl::parse_tree::node> node) {
    if (!node) return node;

    std::string node_type(node->type);

    for (size_t i = 0; i < node->children.size(); ++i) {
        node->children[i] = optimize_ast(std::move(node->children[i]));
    }

    if (is_expr_container(node_type) && node->children.size() >= 3) {
        bool is_binary_seq = true;
        for (size_t i = 1; i < node->children.size(); i += 2) {
            if (i >= node->children.size()) break;
            std::string child_type(node->children[i]->type);
            if (!is_operator(child_type)) {
                is_binary_seq = false;
                break;
            }
            if (i + 1 < node->children.size()) {
                std::string next_type(node->children[i + 1]->type);
                if (is_operator(next_type)) {
                    is_binary_seq = false;
                    break;
                }
            }
        }

        if (is_binary_seq) {
            std::vector<std::unique_ptr<pegtl::parse_tree::node>> new_children;
            new_children.push_back(std::move(node->children[0]));

            for (size_t i = 1; i + 1 < node->children.size(); i += 2) {
                auto& op_node = node->children[i];
                op_node->children.clear();
                op_node->children.push_back(std::move(new_children.back()));
                new_children.pop_back();
                op_node->children.push_back(std::move(node->children[i + 1]));
                new_children.push_back(std::move(op_node));
            }

            if (new_children.size() == 1) {
                return std::move(new_children[0]);
            }

            node->children = std::move(new_children);
        }
    }

    if (is_expr_container(node_type) && node->children.size() == 1) {
        return std::move(node->children[0]);
    }

    // Remove single-child postfix_expr (when no % operator present)
    if (node_type == "struct excel::postfix_expr" && node->children.size() == 1) {
        return std::move(node->children[0]);
    }

    return node;
}

void print_ast(const pegtl::parse_tree::node& node, int indent = 0) {
    std::string indentation(indent * 2, ' ');
    std::string type_name(node.type);

    if (type_name.find("struct excel::") == 0) {
        type_name = type_name.substr(14);
    }
    else if (type_name.find("excel::") == 0) {
        type_name = type_name.substr(7);
    }

    if (type_name == "argument_list") {
        type_name = "arguments";
    }
    else if (type_name == "expression") {
        type_name = "arg";
    }

    std::cout << indentation << "[" << type_name << "]";

    if (node.has_content() && node.children.empty()) {
        std::cout << " = \"" << node.string() << "\"";
    }

    std::cout << std::endl;

    for (const auto& child : node.children) {
        print_ast(*child, indent + 1);
    }
}

// ============================================================================
// AST to String Converter - Reconstruct formula text from optimized AST
// ============================================================================

namespace {
    // Helper to get simplified node type name
    std::string get_simple_type(const pegtl::parse_tree::node& node) {
        std::string type_name(node.type);
        if (type_name.find("struct excel::") == 0) {
            return type_name.substr(14);
        }
        else if (type_name.find("excel::") == 0) {
            return type_name.substr(7);
        }
        return type_name;
    }

    // Check if node type needs parentheses in certain contexts
    bool is_binary_expr(const std::string& type) {
        return type == "add_expr" || type == "mult_expr" || type == "power_expr" ||
            type == "concat_expr" || type == "compare_expr";
    }
}

std::string to_string(const pegtl::parse_tree::node& node) {
    std::string node_type = get_simple_type(node);

    // Leaf nodes with content
    if (node.has_content() && node.children.empty()) {
        return node.string();
    }

    // String literal - keep quotes
    if (node_type == "string_literal") {
        return node.string();
    }

    // Number
    if (node_type == "number") {
        return node.string();
    }

    // Cell reference
    if (node_type == "cell_ref" || node_type == "cell_address") {
        return node.string();
    }

    // Range
    if (node_type == "range") {
        return node.string();
    }

    // Named range
    if (node_type == "named_range") {
        return node.string();
    }

    // Structured reference
    if (node_type == "structured_reference") {
        return node.string();
    }

    // Sheet reference components
    if (node_type == "sheet_name" || node_type == "simple_sheet_name" ||
        node_type == "quoted_sheet_name" || node_type == "workbook_name") {
        return node.string();
    }

    // Function call
    if (node_type == "function_call") {
        std::string result;
        std::string func_name;
        std::vector<std::string> args;

        for (const auto& child : node.children) {
            std::string child_type = get_simple_type(*child);
            if (child_type == "function_name") {
                func_name = child->string();
            }
            else if (child_type == "argument_list" || child_type == "arguments") {
                // Collect all arguments
                for (const auto& arg : child->children) {
                    args.push_back(to_string(*arg));
                }
            }
        }

        result = func_name + "(";
        for (size_t i = 0; i < args.size(); ++i) {
            if (i > 0) result += ", ";
            result += args[i];
        }
        result += ")";
        return result;
    }

    // Postfix percent operator
    if (node_type == "postfix_expr") {
        if (node.children.empty()) return "";

        std::string result = to_string(*node.children[0]);

        // Check for percent operator
        for (size_t i = 1; i < node.children.size(); ++i) {
            if (get_simple_type(*node.children[i]) == "percent_op") {
                result += "%";
            }
        }

        return result;
    }

    // Unary operators
    if (node_type == "unary_minus") {
        if (node.children.empty()) return "";
        std::string operand = to_string(*node.children[0]);
        return "-" + operand;
    }

    if (node_type == "unary_plus") {
        if (node.children.empty()) return "";
        std::string operand = to_string(*node.children[0]);
        return "+" + operand;
    }

    // Binary operators
    if (node_type == "power_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + "^" + to_string(*node.children[1]);
    }

    if (node_type == "mult_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + "*" + to_string(*node.children[1]);
    }

    if (node_type == "div_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + "/" + to_string(*node.children[1]);
    }

    if (node_type == "add_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + "+" + to_string(*node.children[1]);
    }

    if (node_type == "sub_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + "-" + to_string(*node.children[1]);
    }

    if (node_type == "concat_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + "&" + to_string(*node.children[1]);
    }

    if (node_type == "eq_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + "=" + to_string(*node.children[1]);
    }

    if (node_type == "neq_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + "<>" + to_string(*node.children[1]);
    }

    if (node_type == "lt_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + "<" + to_string(*node.children[1]);
    }

    if (node_type == "gt_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + ">" + to_string(*node.children[1]);
    }

    if (node_type == "lte_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + "<=" + to_string(*node.children[1]);
    }

    if (node_type == "gte_op") {
        if (node.children.size() != 2) return "";
        return to_string(*node.children[0]) + ">=" + to_string(*node.children[1]);
    }

    // Expression containers - just recurse to children
    if (node_type == "expression" || node_type == "arg" ||
        node_type == "argument_list" || node_type == "arguments" ||
        node_type == "power_expr" || node_type == "mult_expr" ||
        node_type == "add_expr" || node_type == "concat_expr" ||
        node_type == "compare_expr" || node_type == "unary_expr" ||
        node_type == "primary") {

        if (node.children.size() == 1) {
            return to_string(*node.children[0]);
        }

        // Multiple children - should already be optimized into operator nodes
        std::string result;
        for (const auto& child : node.children) {
            std::string child_str = to_string(*child);
            //if (!result.empty() && !child_str.empty()) {
            //    result += " ";
            //}
            result += child_str;
        }
        return result;
    }

    // Parenthesized expression (from parse tree)
    if (node_type == "paren_expr") {
        if (node.children.empty()) return "()";
        return "(" + to_string(*node.children[0]) + ")";
    }

    // Sheet reference
    if (node_type == "sheet_reference") {
        std::string result;
        for (const auto& child : node.children) {
            result += to_string(*child);
        }
        return result;
    }

    // Simple identifier
    if (node_type == "simple_identifier") {
        return node.string();
    }

    // Default: recurse through children
    if (!node.children.empty()) {
        if (node.children.size() == 1) {
            return to_string(*node.children[0]);
        }

        std::string result;
        for (const auto& child : node.children) {
            std::string child_str = to_string(*child);
            if (!result.empty() && !child_str.empty()) {
                result += " ";
            }
            result += child_str;
        }
        return result;
    }

    return "";
}
