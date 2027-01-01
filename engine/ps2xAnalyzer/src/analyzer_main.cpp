#include "ps2recomp/elf_analyzer.h"
#include <iostream>
#include <string>
#include <string_view>

void printUsage()
{
    std::cout << "PS2 ELF Analyzer\n";
    std::cout << "A tool to analyze PS2 ELF files and generate TOML configuration for PS2Recomp\n\n";
    std::cout << "Usage: ps2_analyzer <input_elf> <output_toml> [sce_symbol_db_dir] [--functions=<csv>]\n";
    std::cout << "  input_elf    Path to the PS2 ELF file\n";
    std::cout << "  output_toml  Path to output TOML configuration file\n";
    std::cout << "  sce_symbol_db_dir  Optional override directory containing symbols.json and tree.json\n";
    std::cout << "                     If omitted, the embedded SCE symbol database is used\n";
    std::cout << "  --functions=<csv>  List of the functions, lines of Name,Start,End,Size, instead of a search\n";
}

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        printUsage();
        return 1;
    }

    std::string elfPath = argv[1];
    std::string tomlPath = argv[2];
    std::string sceSymbolDbPath;
    std::string functionListPath;
    for (int i = 3; i < argc; ++i)
    {
        const std::string option = argv[i];
        constexpr std::string_view kFunctions = "--functions=";
        if (option.rfind(kFunctions, 0) == 0)
            functionListPath = option.substr(kFunctions.size());
        else
            sceSymbolDbPath = option;
    }

    std::cout << "PS2 ELF Analyzer\n";
    std::cout << "----------------\n";
    std::cout << "Input ELF: " << elfPath << "\n";
    std::cout << "Output TOML: " << tomlPath << "\n\n";
    if (!sceSymbolDbPath.empty())
    {
        std::cout << "SCE symbol DB: " << sceSymbolDbPath << "\n\n";
    }
    else
    {
        std::cout << "SCE symbol DB: embedded\n\n";
    }

    try
    {
        ps2recomp::ElfAnalyzer analyzer(elfPath);
        if (!sceSymbolDbPath.empty())
        {
            analyzer.setSceSymbolDatabasePath(sceSymbolDbPath);
        }
 
        if (!functionListPath.empty())
        {
            analyzer.setFunctionListPath(functionListPath);
        }

        if (!analyzer.analyze())
        {
            std::cerr << "Failed to analyze ELF file\n";
            return 1;
        }
 
        if (!analyzer.generateToml(tomlPath))
        {
            std::cerr << "Failed to generate TOML configuration\n";
            return 1;
        }

        std::cout << "\nAnalysis complete\n";
        std::cout << "TOML configuration has been written to: " << tomlPath << "\n";
        std::cout << "\nYou can now use this configuration with PS2Recomp:\n";
        std::cout << "  ps2recomp " << tomlPath << "\n";

        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
