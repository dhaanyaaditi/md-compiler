// src/main.cpp
// CLI entry point: reads a markdown file, compiles it to HTML, writes output.
#include "lexer.h"
#include "block_parser.h"
#include "codegen.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>

static std::string read_file(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Could not open file: " + path);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

static void write_file(const std::string& path, const std::string& content) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("Could not write file: " + path);
    out << content;
}

static void print_usage() {
    std::cout << "md-compiler — Markdown to HTML compiler\n\n"
              << "Usage:\n"
              << "  md-compiler <input.md> [-o output.html]\n\n"
              << "Options:\n"
              << "  -o <file>   Output HTML file (default: stdout)\n"
              << "  -h, --help  Show this help message\n";
}

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage();
        return 1;
    }

    std::string input_path;
    std::string output_path;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            print_usage();
            return 0;
        } else if (arg == "-o" && i + 1 < argc) {
            output_path = argv[++i];
        } else if (input_path.empty()) {
            input_path = arg;
        }
    }

    if (input_path.empty()) {
        std::cerr << "Error: no input file specified\n";
        print_usage();
        return 1;
    }

    try {
        std::string source = read_file(input_path);

        Lexer lexer(source);
        auto lines = lexer.tokenize();

        BlockParser parser(lines);
        Document doc = parser.parse();

        CodeGenerator codegen(doc);
        std::string html = codegen.generate();

        if (output_path.empty()) {
            std::cout << html;
        } else {
            write_file(output_path, html);
            std::cout << "Compiled " << input_path << " -> " << output_path << "\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}
