#pragma once
#include <functional>
#include "parser.h"
// ============================================================================
// Formula Evaluator Class
// ============================================================================

namespace excel {

    // Value types that formulas can produce
    struct CellValue {
        enum class Type { Number, String, Boolean, Error, Empty };

        Type type;
        double number_value;
        std::string string_value;
        bool bool_value;

        CellValue() : type(Type::Empty), number_value(0.0), bool_value(false) {}

        static CellValue from_number(double val) {
            CellValue cv;
            cv.type = Type::Number;
            cv.number_value = val;
            return cv;
        }

        static CellValue from_string(const std::string& val) {
            CellValue cv;
            cv.type = Type::String;
            cv.string_value = val;
            return cv;
        }

        static CellValue from_bool(bool val) {
            CellValue cv;
            cv.type = Type::Boolean;
            cv.bool_value = val;
            return cv;
        }

        static CellValue from_error(const std::string& err) {
            CellValue cv;
            cv.type = Type::Error;
            cv.string_value = err;
            return cv;
        }

        static CellValue empty() {
            return CellValue();
        }

        // Convert to number (for calculations)
        double to_number() const {
            switch (type) {
            case Type::Number: return number_value;
            case Type::Boolean: return bool_value ? 1.0 : 0.0;
            case Type::String:
                try {
                    return std::stod(string_value);
                }
                catch (...) {
                    return 0.0;
                }
            case Type::Empty: return 0.0;
            case Type::Error: return 0.0;
            }
            return 0.0;
        }

        // Convert to string
        std::string to_string() const {
            switch (type) {
            case Type::Number: return std::to_string(number_value);
            case Type::Boolean: return bool_value ? "TRUE" : "FALSE";
            case Type::String: return string_value;
            case Type::Empty: return "";
            case Type::Error: return string_value;
            }
            return "";
        }

        // Convert to boolean
        bool to_bool() const {
            switch (type) {
            case Type::Number: return number_value != 0.0;
            case Type::Boolean: return bool_value;
            case Type::String: return !string_value.empty();
            case Type::Empty: return false;
            case Type::Error: return false;
            }
            return false;
        }
    };

    // Callback types
    // Get cell value: takes cell reference (e.g., "A1", "Sheet1!B2"), returns value
    using CellValueGetter = std::function<CellValue(const std::string& cell_ref)>;

    // Get range values: takes range reference (e.g., "A1:B10"), returns vector of values
    using RangeValueGetter = std::function<std::vector<CellValue>(const std::string& range_ref)>;

    // Evaluate function: takes function name and arguments, returns result
    using FunctionEvaluator = std::function<CellValue(const std::string& func_name,
        const std::vector<CellValue>& args)>;

    // Formula Evaluator Class
    class FormulaEvaluator {
    private:
        std::unique_ptr<pegtl::parse_tree::node> ast_root_;
        CellValueGetter cell_getter_;
        RangeValueGetter range_getter_;
        FunctionEvaluator function_evaluator_;

        // Helper to get node type name without namespace
        std::string get_node_type(const pegtl::parse_tree::node& node) const {
            std::string type_name(node.type);
            if (type_name.find("struct excel::") == 0) {
                return type_name.substr(14);
            }
            else if (type_name.find("excel::") == 0) {
                return type_name.substr(7);
            }
            return type_name;
        }

        // Helper to extract string content from quoted strings
        std::string unquote_string(const std::string& quoted) const {
            if (quoted.size() >= 2 && quoted.front() == '"' && quoted.back() == '"') {
                std::string result;
                for (size_t i = 1; i < quoted.size() - 1; ++i) {
                    if (quoted[i] == '"' && i + 1 < quoted.size() - 1 && quoted[i + 1] == '"') {
                        result += '"';
                        ++i; // Skip the second quote
                    }
                    else {
                        result += quoted[i];
                    }
                }
                return result;
            }
            return quoted;
        }

        // Helper to extract sheet name from quoted sheet name
        std::string unquote_sheet_name(const std::string& quoted) const {
            if (quoted.size() >= 2 && quoted.front() == '\'' && quoted.back() == '\'') {
                std::string result;
                for (size_t i = 1; i < quoted.size() - 1; ++i) {
                    if (quoted[i] == '\'' && i + 1 < quoted.size() - 1 && quoted[i + 1] == '\'') {
                        result += '\'';
                        ++i;
                    }
                    else {
                        result += quoted[i];
                    }
                }
                return result;
            }
            return quoted;
        }

        // Recursive node evaluation
        CellValue evaluate_node(const pegtl::parse_tree::node& node) const {
            std::string node_type = get_node_type(node);

            // Leaf nodes
            if (node_type == "number") {
                return CellValue::from_number(std::stod(node.string()));
            }

            if (node_type == "string_literal") {
                return CellValue::from_string(unquote_string(node.string()));
            }

            if (node_type == "cell_ref") {
                if (cell_getter_) {
                    return cell_getter_(node.string());
                }
                return CellValue::from_error("#REF!");
            }

            if (node_type == "range") {
                if (range_getter_) {
                    auto values = range_getter_(node.string());
                    // For now, return first value (in real implementation, this depends on context)
                    if (!values.empty()) {
                        return values[0];
                    }
                }
                return CellValue::from_error("#REF!");
            }

            if (node_type == "named_range") {
                // Treat named range as cell reference
                if (cell_getter_) {
                    return cell_getter_(node.string());
                }
                return CellValue::from_error("#NAME?");
            }

            if (node_type == "structured_reference") {
                // Treat structured reference as named range
                if (cell_getter_) {
                    return cell_getter_(node.string());
                }
                return CellValue::from_error("#REF!");
            }

            // Function call
            if (node_type == "function_call") {
                std::string func_name;
                std::vector<CellValue> args;

                for (const auto& child : node.children) {
                    std::string child_type = get_node_type(*child);
                    if (child_type == "function_name") {
                        func_name = child->string();
                    }
                    else if (child_type == "argument_list" || child_type == "arguments") {
                        // Evaluate all arguments
                        for (const auto& arg_node : child->children) {
                            args.push_back(evaluate_node(*arg_node));
                        }
                    }
                }

                if (function_evaluator_) {
                    return function_evaluator_(func_name, args);
                }

                // Built-in functions fallback
                return evaluate_builtin_function(func_name, args);
            }

            // Postfix percent operator
            if (node_type == "postfix_expr") {
                if (node.children.empty()) {
                    return CellValue::from_error("#VALUE!");
                }

                CellValue value = evaluate_node(*node.children[0]);

                // Check if percent operator is present
                if (node.children.size() > 1) {
                    for (size_t i = 1; i < node.children.size(); ++i) {
                        if (get_node_type(*node.children[i]) == "percent_op") {
                            return CellValue::from_number(value.to_number() / 100.0);
                        }
                    }
                }

                return value;
            }

            // Unary operators
            if (node_type == "unary_minus") {
                if (node.children.empty()) {
                    return CellValue::from_error("#VALUE!");
                }
                CellValue value = evaluate_node(*node.children[0]);
                return CellValue::from_number(-value.to_number());
            }

            if (node_type == "unary_plus") {
                if (node.children.empty()) {
                    return CellValue::from_error("#VALUE!");
                }
                return evaluate_node(*node.children[0]);
            }

            // Binary operators
            if (node_type == "add_op") {
                return apply_binary_op(node, [](double a, double b) { return a + b; });
            }

            if (node_type == "sub_op") {
                return apply_binary_op(node, [](double a, double b) { return a - b; });
            }

            if (node_type == "mult_op") {
                return apply_binary_op(node, [](double a, double b) { return a * b; });
            }

            if (node_type == "div_op") {
                return apply_binary_op(node, [](double a, double b) {
                    if (b == 0.0) return std::numeric_limits<double>::quiet_NaN();
                    return a / b;
                    });
            }

            if (node_type == "power_op") {
                return apply_binary_op(node, [](double a, double b) { return std::pow(a, b); });
            }

            if (node_type == "concat_op") {
                if (node.children.size() != 2) {
                    return CellValue::from_error("#VALUE!");
                }
                CellValue left = evaluate_node(*node.children[0]);
                CellValue right = evaluate_node(*node.children[1]);
                return CellValue::from_string(left.to_string() + right.to_string());
            }

            // Comparison operators
            if (node_type == "eq_op") {
                if (node.children.size() != 2) return CellValue::from_error("#VALUE!");
                CellValue left = evaluate_node(*node.children[0]);
                CellValue right = evaluate_node(*node.children[1]);
                return CellValue::from_bool(compare_values(left, right) == 0);
            }

            if (node_type == "neq_op") {
                if (node.children.size() != 2) return CellValue::from_error("#VALUE!");
                CellValue left = evaluate_node(*node.children[0]);
                CellValue right = evaluate_node(*node.children[1]);
                return CellValue::from_bool(compare_values(left, right) != 0);
            }

            if (node_type == "lt_op") {
                if (node.children.size() != 2) return CellValue::from_error("#VALUE!");
                CellValue left = evaluate_node(*node.children[0]);
                CellValue right = evaluate_node(*node.children[1]);
                return CellValue::from_bool(compare_values(left, right) < 0);
            }

            if (node_type == "gt_op") {
                if (node.children.size() != 2) return CellValue::from_error("#VALUE!");
                CellValue left = evaluate_node(*node.children[0]);
                CellValue right = evaluate_node(*node.children[1]);
                return CellValue::from_bool(compare_values(left, right) > 0);
            }

            if (node_type == "lte_op") {
                if (node.children.size() != 2) return CellValue::from_error("#VALUE!");
                CellValue left = evaluate_node(*node.children[0]);
                CellValue right = evaluate_node(*node.children[1]);
                return CellValue::from_bool(compare_values(left, right) <= 0);
            }

            if (node_type == "gte_op") {
                if (node.children.size() != 2) return CellValue::from_error("#VALUE!");
                CellValue left = evaluate_node(*node.children[0]);
                CellValue right = evaluate_node(*node.children[1]);
                return CellValue::from_bool(compare_values(left, right) >= 0);
            }

            // Container nodes - evaluate children
            if (!node.children.empty()) {
                return evaluate_node(*node.children[0]);
            }

            return CellValue::from_error("#VALUE!");
        }

        // Apply binary arithmetic operation
        CellValue apply_binary_op(const pegtl::parse_tree::node& node,
            std::function<double(double, double)> op) const {
            if (node.children.size() != 2) {
                return CellValue::from_error("#VALUE!");
            }

            CellValue left = evaluate_node(*node.children[0]);
            CellValue right = evaluate_node(*node.children[1]);

            double result = op(left.to_number(), right.to_number());

            if (std::isnan(result)) {
                return CellValue::from_error("#DIV/0!");
            }

            return CellValue::from_number(result);
        }

        // Compare two values
        int compare_values(const CellValue& left, const CellValue& right) const {
            // Numbers
            if (left.type == CellValue::Type::Number && right.type == CellValue::Type::Number) {
                if (left.number_value < right.number_value) return -1;
                if (left.number_value > right.number_value) return 1;
                return 0;
            }

            // Strings
            std::string ls = left.to_string();
            std::string rs = right.to_string();
            if (ls < rs) return -1;
            if (ls > rs) return 1;
            return 0;
        }

        // Built-in functions
        CellValue evaluate_builtin_function(const std::string& func_name,
            const std::vector<CellValue>& args) const {
            std::string upper_func = func_name;
            std::transform(upper_func.begin(), upper_func.end(), upper_func.begin(), ::toupper);

            // SUM (and localized versions)
            if (upper_func == "SUM" || upper_func == "СУММ" || upper_func == "求和") {
                double sum = 0.0;
                for (const auto& arg : args) {
                    sum += arg.to_number();
                }
                return CellValue::from_number(sum);
            }

            // AVERAGE
            if (upper_func == "AVERAGE" || upper_func == "СРЗНАЧ" || upper_func == "平均值") {
                if (args.empty()) return CellValue::from_error("#DIV/0!");
                double sum = 0.0;
                for (const auto& arg : args) {
                    sum += arg.to_number();
                }
                return CellValue::from_number(sum / args.size());
            }

            // IF
            if (upper_func == "IF") {
                if (args.size() < 2) return CellValue::from_error("#VALUE!");
                bool condition = args[0].to_bool();
                if (condition) {
                    return args[1];
                }
                else {
                    return args.size() > 2 ? args[2] : CellValue::from_bool(false);
                }
            }

            // COUNT
            if (upper_func == "COUNT") {
                return CellValue::from_number(static_cast<double>(args.size()));
            }

            // MIN
            if (upper_func == "MIN") {
                if (args.empty()) return CellValue::from_number(0.0);
                double min_val = args[0].to_number();
                for (const auto& arg : args) {
                    min_val = std::min(min_val, arg.to_number());
                }
                return CellValue::from_number(min_val);
            }

            // MAX
            if (upper_func == "MAX") {
                if (args.empty()) return CellValue::from_number(0.0);
                double max_val = args[0].to_number();
                for (const auto& arg : args) {
                    max_val = std::max(max_val, arg.to_number());
                }
                return CellValue::from_number(max_val);
            }

            return CellValue::from_error("#NAME?");
        }

    public:
        FormulaEvaluator(std::unique_ptr<pegtl::parse_tree::node> ast_root,
            CellValueGetter cell_getter = nullptr,
            RangeValueGetter range_getter = nullptr,
            FunctionEvaluator function_evaluator = nullptr)
            : ast_root_(std::move(ast_root))
            , cell_getter_(cell_getter)
            , range_getter_(range_getter)
            , function_evaluator_(function_evaluator)
        {
        }

        // Evaluate the formula
        CellValue evaluate() const {
            if (!ast_root_) {
                return CellValue::from_error("#NULL!");
            }
            return evaluate_node(*ast_root_);
        }

        // Get the AST (for debugging)
        const pegtl::parse_tree::node* get_ast() const {
            return ast_root_.get();
        }
    };

} // namespace excel
