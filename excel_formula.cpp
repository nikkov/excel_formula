#include <map>
#include "evaluator.h"

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    std::cout << "Excel Formula Parser with UTF-8 Support\n";
    std::cout << "========================================\n\n";

    std::vector<std::string> test_formulas = {
        "=42",
        "=3.14159",
        "=Sales",
        "=Total_Revenue",
        "=Q1.Sales",
        "=SUM(Sales)",
        "=Sales+Expenses",
        "=Sales*1.1",
        "=Продажи",
        "=Общий_Доход",
        "=СУММ(Продажи)",
        "=Продажи+Расходы",
        "=销售额",
        "=总收入",
        "=求和(销售额)",
        "=売上高",
        "=合計売上",
        "=المبيعات",
        "=الإيرادات",
        "='Продажи 2024'!A1",
        "='销售数据'!B2",
        "='データ'!C3",
        "='المبيعات'!D4",
        "=СУММ('Продажи 2024'!A1:A10)",
        "=СУММ(A1:A10)",
        "=СРЗНАЧ(A1:A10)",
        "=求和(A1:A10)",
        "=平均值(A1:A10)",
        "=СУММ(Продажи)",
        "=求和(销售额)",
        "=IF(销售额>1000000, \"高\", \"低\")",
        "=Продажи*Цена",
        "='Лист1'!Продажи+'Лист2'!Расходы",
        "=1E5",
        "=1.5E-10",
        "=A1",
        "=$B$2",
        "=Sheet1!A1",
        "=A1:B10",
        "=Sheet1!A1:B10",
        "=2+3",
        "=A1+B1*C1",
        "=\"Hello\"",
        "=\"Привет \" & \"Мир\"",
        "=\"你好 \" & \"世界\"",
        "=A1>10",
        "=Продажи>=Цель",
        "=SUM(A1:A10)",
        "=AVERAGE(Sales)",
        "=IF(A1>0, \"Positive\", \"Negative\")",
        "=IF(Продажи>Цель, \"Выполнено\", \"Не выполнено\")",
        "=SUM(A1:A10)+AVERAGE(B1:B10)",
        "=IF(Sales>Target, Sales*1.1, Sales)",
        "=СУММ(Продажи)+СРЗНАЧ(Расходы)",
    };

    int success_count = 0;
    int error_count = 0;

    for (size_t i = 0; i < test_formulas.size(); ++i) {
        const auto& formula = test_formulas[i];

        std::cout << "Test #" << (i + 1) << "\n";
        std::cout << "Formula: " << formula << "\n";
        std::cout << "----------------------------------------\n";

        try {
            pegtl::memory_input input(formula, "formula");
            auto root = pegtl::parse_tree::parse<excel::grammar, excel::selector>(input);

            if (root) {
                root = optimize_ast(std::move(root));
                std::cout << "Optimized AST:\n";
                print_ast(*root, 0);
                success_count++;
            }
            else {
                std::cout << "ERROR: Parse failed (no root node)\n";
                error_count++;
            }
        }
        catch (const pegtl::parse_error& e) {
            std::cerr << "ERROR: " << e.what() << "\n";
            error_count++;
        }
        catch (const std::exception& e) {
            std::cerr << "ERROR: " << e.what() << "\n";
            error_count++;
        }

        std::cout << "\n";
    }

    std::cout << "========================================\n";
    std::cout << "Parsing complete.\n";
    std::cout << "Total tests: " << test_formulas.size() << "\n";
    std::cout << "Success: " << success_count << "\n";
    std::cout << "Errors: " << error_count << "\n";

    // ========================================================================
    // FORMULA EVALUATION EXAMPLES
    // ========================================================================
    std::cout << "\n\n========================================\n";
    std::cout << "Formula Evaluation Examples\n";
    std::cout << "========================================\n\n";

    // Mock cell storage
    std::map<std::string, double> mock_cells = {
        {"A1", 100.0},
        {"A2", 200.0},
        {"A3", 300.0},
        {"B1", 50.0},
        {"B2", 75.0},
        {"Sales", 1000000.0},
        {"Expenses", 750000.0},
        {"Target", 800000.0},
        {"Q1.Sales", 250000.0},
        {"Продажи", 500000.0},
        {"Расходы", 300000.0},
        {"Цена", 1.5}
    };

    // Cell value getter
    excel::CellValueGetter cell_getter = [&mock_cells](const std::string& ref) -> excel::CellValue {
        auto it = mock_cells.find(ref);
        if (it != mock_cells.end()) {
            return excel::CellValue::from_number(it->second);
        }
        return excel::CellValue::from_error("#REF!");
        };

    // Range value getter
    excel::RangeValueGetter range_getter = [&mock_cells](const std::string& ref) -> std::vector<excel::CellValue> {
        // Simple implementation: return A1:A3
        if (ref.find("A1:A3") != std::string::npos) {
            return {
                excel::CellValue::from_number(100.0),
                excel::CellValue::from_number(200.0),
                excel::CellValue::from_number(300.0)
            };
        }
        return {};
        };

    // Custom function evaluator (optional - overrides built-ins)
    excel::FunctionEvaluator func_evaluator = nullptr;

    // Test formulas for evaluation
    std::vector<std::string> eval_formulas = {
        "=42",
        "=2+3*4",
        "=50%",
        "=A1",
        "=A1+B1",
        "=A1*10%",
        "=SUM(100, 200, 300)",
        "=AVERAGE(100, 200, 300)",
        "=IF(A1>50, \"High\", \"Low\")",
        "=Sales-Expenses",
        "=Sales>Target",
        "=Q1.Sales*1.1",
        "=Продажи*Цена",
        "=\"Hello \" & \"World\"",
        "=-A1",
        "=2^3",
        "=100/3"
    };

    for (const auto& formula : eval_formulas) {
        std::cout << "Formula: " << formula << "\n";

        try {
            pegtl::memory_input input(formula, "formula");
            auto root = pegtl::parse_tree::parse<excel::grammar, excel::selector>(input);

            if (root) {
                root = optimize_ast(std::move(root));

                // Create evaluator and calculate
                excel::FormulaEvaluator evaluator(std::move(root), cell_getter, range_getter, func_evaluator);
                excel::CellValue result = evaluator.evaluate();

                std::cout << "Result: ";
                switch (result.type) {
                case excel::CellValue::Type::Number:
                    std::cout << result.number_value << " (Number)\n";
                    break;
                case excel::CellValue::Type::String:
                    std::cout << "\"" << result.string_value << "\" (String)\n";
                    break;
                case excel::CellValue::Type::Boolean:
                    std::cout << (result.bool_value ? "TRUE" : "FALSE") << " (Boolean)\n";
                    break;
                case excel::CellValue::Type::Error:
                    std::cout << result.string_value << " (Error)\n";
                    break;
                case excel::CellValue::Type::Empty:
                    std::cout << "(Empty)\n";
                    break;
                }
            }
        }
        catch (const std::exception& e) {
            std::cerr << "ERROR: " << e.what() << "\n";
        }

        std::cout << "\n";
    }

    // Test formulas for evaluation
    std::vector<std::string> eval_formulas_text = {
        "=42",
        "=2+3*4",
        "=50%",
        "=A1",
        "=A1+B1",
        "=A1*10%",
        "=SUM(100, 200, 300)",
        "=AVERAGE(100, 200, 300)",
        "=IF(A1>50, \"High\", \"Low\")",
        "=Sales-Expenses",
        "=Sales>Target",
        "=Q1.Sales*1.1",
        "=Продажи*Цена",
        "=\"Hello \" & \"World\"",
        "=-A1",
        "=2^3",
        "=100/3",
        "=(2+3)*4",
        "=SUM(A1:A3)",
        "='Sheet1'!A1+B2",
        "=IF(SUM(A1:A10)>50, \"High\", \"Low\")",
    };

    for (const auto& formula : eval_formulas_text) {
        std::cout << "Formula: " << formula << "\n";

        try {
            pegtl::memory_input input(formula, "formula");
            auto root = pegtl::parse_tree::parse<excel::grammar, excel::selector>(input);

            if (root) {
                root = optimize_ast(std::move(root));

                // Reconstruct formula from AST
                std::string reconstructed = to_string(*root);
                std::cout << "Reconstructed: =" << reconstructed << "\n";

                // Create evaluator and calculate
                excel::FormulaEvaluator evaluator(std::move(root), cell_getter, range_getter, func_evaluator);
                excel::CellValue result = evaluator.evaluate();

                std::cout << "Result: ";
                switch (result.type) {
                case excel::CellValue::Type::Number:
                    std::cout << result.number_value << " (Number)\n";
                    break;
                case excel::CellValue::Type::String:
                    std::cout << "\"" << result.string_value << "\" (String)\n";
                    break;
                case excel::CellValue::Type::Boolean:
                    std::cout << (result.bool_value ? "TRUE" : "FALSE") << " (Boolean)\n";
                    break;
                case excel::CellValue::Type::Error:
                    std::cout << result.string_value << " (Error)\n";
                    break;
                case excel::CellValue::Type::Empty:
                    std::cout << "(Empty)\n";
                    break;
                }
            }
        }
        catch (const std::exception& e) {
            std::cerr << "ERROR: " << e.what() << "\n";
        }

        std::cout << "\n";
    }

    return 0;
}
