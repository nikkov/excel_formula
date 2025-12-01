#include <map>
#include "evaluator.h"

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    std::cout << "Excel Formula Parser with UTF-8 Support\n";
    std::cout << "========================================\n\n";

    auto calc_result_to_string = [](const excel::CellValue& result) {
        std::string text = "Result: ";

        switch (result.type) {
        case excel::CellValue::Type::Number:
            text += std::to_string(result.number_value) + " (Number)\n";
            break;
        case excel::CellValue::Type::String:
            text += "\"" + result.string_value + "\" (String)\n";
            break;
        case excel::CellValue::Type::Boolean:
            text += std::string(result.bool_value ? "TRUE" : "FALSE") + " (Boolean)\n";
            break;
        case excel::CellValue::Type::Error:
            text += result.string_value + " (Error)\n";
            break;
        case excel::CellValue::Type::Empty:
            text += "(Empty)\n";
            break;
        }
        return text;
    };

    std::vector<std::string> test_formulas = {
        // Constants
        "=42",
        "=3.14159",
        "=1E5",
        "=1.5E-10",
        "=\"Hello\"",
        // Arithmetic with constants
        "=2+3",
        "=2+3*4",
        "=2^3",
        "=100/3",
        "=(2+3)*4",
        "=\"Привет \"&\"Мир\"",
        "=\"Hello \"&\"World\"",
        // References and ranges
        "=A1",
        "=$B$2",
        "=Sheet1!A1",
        "=A1:B10",
        "=Sheet1!A1:B10",
        "='Продажи 2024'!A1",
        // Named references
        "=Sales",
        "=Total_Revenue",
        "=Q1.Sales",
        "=Продажи",
        "=Общий_Доход",
        // Operators
        "=-A1",
        "=A1+B1*C1",
        "=A1>10",
        "=A1+B1",
        "='Sheet1'!A1+B2",
        "=Sales+Expenses",
        "=Sales*1.1",
        "=Q1.Sales*1.1",
        "=Продажи+Расходы",
        "=Продажи*Цена",
        "='Лист1'!Продажи+'Лист2'!Расходы",
        "=Продажи>=Цель",
        "=Sales-Expenses",
        "=Sales>Target",
        // Percent operator test,
        "=50%",
        "=100%",
        "=-50%",
        "=50%+50%",
        "=100*50%",
        "=A1%",
        "=A1*10%",
        "=SUM(A1:A10)*5%",
        "=СУММ(СРЗНАЧ(Доходы)-СРЗНАЧ(Расходы))%",
        // Functions
        "=SUM(100, 200, 300)",
        "=AVERAGE(100, 200, 300)",
        "=SUM(Sales)",
        "=СУММ(Продажи)",
        "=СУММ('Продажи 2024'!A1:A10)",
        "=СУММ(A1:A10)",
        "=СРЗНАЧ(A1:A10)",
        "=SUM(A1:A10)",
        "=AVERAGE(Sales)",
        "=IF(A1>0, \"Positive\", \"Negative\")",
        "=IF(Продажи>Цель, \"Выполнено\", \"Не выполнено\")",
        "=SUM(A1:A10)+AVERAGE(B1:B10)",
        "=IF(Sales>Target, Sales*1.1, Sales)",
        "=СУММ(Продажи)+СРЗНАЧ(Расходы)",
        "=СУММ(СРЗНАЧ(Доходы)-СРЗНАЧ(Расходы))",
        "=IF(A1>50, \"High\", \"Low\")",
        "=SUM(A1:A3)",
        "=IFERROR(AVERAGEIF($B$4:'Лист-7_8'!$B$34, \"<=\"&TODAY()-1, K4:K34), 0)",
    };

    int success_count = 0;
    int error_count = 0;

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
                std::string reconstructed = "=" + to_string(*root);
                std::cout << "Reconstructed: " << reconstructed << "\n";
                assert(formula == reconstructed);

                excel::FormulaEvaluator evaluator(std::move(root), cell_getter, range_getter, func_evaluator);
                excel::CellValue result = evaluator.evaluate();
                std::cout << calc_result_to_string(result) << "\n";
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

    return 0;
}
