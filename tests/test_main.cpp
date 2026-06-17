// tests/test_main.cpp
// Minimal hand-rolled test framework — no external dependencies.
#include "lexer.h"
#include "block_parser.h"
#include "inline_parser.h"
#include "codegen.h"
#include <iostream>
#include <sstream>
#include <vector>
#include <functional>
#include <cstdlib>

static int tests_run = 0;
static int tests_passed = 0;
static std::vector<std::string> failures;

#define CHECK(cond, name) do { \
    tests_run++; \
    if (cond) { tests_passed++; } \
    else { failures.push_back(name); std::cout << "  FAIL  " << name << "\n"; } \
} while (0)

static std::string compile(const std::string& md) {
    Lexer lexer(md);
    auto lines = lexer.tokenize();
    BlockParser parser(lines);
    Document doc = parser.parse();
    CodeGenerator gen(doc);
    return gen.generate();
}

static bool contains(const std::string& haystack, const std::string& needle) {
    return haystack.find(needle) != std::string::npos;
}

// ── Lexer tests ────────────────────────────────────────────────────────────
void test_lexer() {
    std::cout << "\n[Lexer]\n";

    {
        Lexer l("# Hello");
        auto lines = l.tokenize();
        CHECK(lines.size() == 1, "lexer_single_heading_line");
        CHECK(lines[0].type == LineType::Heading, "lexer_heading_type");
        CHECK(lines[0].heading_level == 1, "lexer_heading_level_1");
        CHECK(lines[0].content == "Hello", "lexer_heading_content");
    }
    {
        Lexer l("### Sub");
        auto lines = l.tokenize();
        CHECK(lines[0].heading_level == 3, "lexer_heading_level_3");
    }
    {
        Lexer l("```cpp");
        auto lines = l.tokenize();
        CHECK(lines[0].type == LineType::FenceOpen, "lexer_fence_open");
        CHECK(lines[0].fence_lang == "cpp", "lexer_fence_lang");
    }
    {
        Lexer l("> quoted text");
        auto lines = l.tokenize();
        CHECK(lines[0].type == LineType::Blockquote, "lexer_blockquote");
        CHECK(lines[0].content == "quoted text", "lexer_blockquote_content");
    }
    {
        Lexer l("- item one");
        auto lines = l.tokenize();
        CHECK(lines[0].type == LineType::UnorderedItem, "lexer_unordered_item");
    }
    {
        Lexer l("1. first item");
        auto lines = l.tokenize();
        CHECK(lines[0].type == LineType::OrderedItem, "lexer_ordered_item");
        CHECK(lines[0].order_num == 1, "lexer_ordered_num");
    }
    {
        Lexer l("- [x] done task");
        auto lines = l.tokenize();
        CHECK(lines[0].is_task, "lexer_task_item");
        CHECK(lines[0].task_checked, "lexer_task_checked");
    }
    {
        Lexer l("- [ ] todo task");
        auto lines = l.tokenize();
        CHECK(lines[0].is_task, "lexer_task_unchecked_is_task");
        CHECK(!lines[0].task_checked, "lexer_task_unchecked");
    }
    {
        Lexer l("---");
        auto lines = l.tokenize();
        CHECK(lines[0].type == LineType::ThematicBreak, "lexer_thematic_break");
    }
    {
        Lexer l("| a | b |\n| - | - |");
        auto lines = l.tokenize();
        CHECK(lines[0].type == LineType::TableRow, "lexer_table_row");
        CHECK(lines[1].type == LineType::TableSep, "lexer_table_sep");
    }
    {
        Lexer l("");
        auto lines = l.tokenize();
        CHECK(lines.empty() || lines[0].type == LineType::Blank, "lexer_empty_input");
    }
}

// ── Block parser tests ────────────────────────────────────────────────────
void test_block_parser() {
    std::cout << "\n[Block Parser]\n";

    {
        Lexer l("# Title\n\nSome paragraph text.");
        BlockParser p(l.tokenize());
        Document doc = p.parse();
        CHECK(doc.blocks.size() == 2, "block_heading_and_paragraph");
        CHECK(doc.blocks[0]->type == BlockType::Heading, "block_first_is_heading");
        CHECK(doc.blocks[1]->type == BlockType::Paragraph, "block_second_is_paragraph");
    }
    {
        Lexer l("```python\nprint('hi')\n```");
        BlockParser p(l.tokenize());
        Document doc = p.parse();
        CHECK(doc.blocks.size() == 1, "block_code_block_count");
        CHECK(doc.blocks[0]->type == BlockType::CodeBlock, "block_code_type");
        CHECK(doc.blocks[0]->lang == "python", "block_code_lang");
        CHECK(contains(doc.blocks[0]->text, "print"), "block_code_content");
    }
    {
        Lexer l("- one\n- two\n- three");
        BlockParser p(l.tokenize());
        Document doc = p.parse();
        CHECK(doc.blocks[0]->type == BlockType::UnorderedList, "block_unordered_list");
        CHECK(doc.blocks[0]->children.size() == 3, "block_list_item_count");
    }
    {
        Lexer l("1. first\n2. second");
        BlockParser p(l.tokenize());
        Document doc = p.parse();
        CHECK(doc.blocks[0]->type == BlockType::OrderedList, "block_ordered_list");
    }
    {
        Lexer l("> line one\n> line two");
        BlockParser p(l.tokenize());
        Document doc = p.parse();
        CHECK(doc.blocks[0]->type == BlockType::Blockquote, "block_blockquote_type");
        CHECK(!doc.blocks[0]->children.empty(), "block_blockquote_has_children");
    }
    {
        Lexer l("| Name | Age |\n| --- | --- |\n| Alice | 30 |");
        BlockParser p(l.tokenize());
        Document doc = p.parse();
        CHECK(doc.blocks[0]->type == BlockType::Table, "block_table_type");
        CHECK(doc.blocks[0]->children.size() == 2, "block_table_rows"); // header + 1 body row
    }
    {
        Lexer l("Title\n=====");
        BlockParser p(l.tokenize());
        Document doc = p.parse();
        CHECK(doc.blocks[0]->type == BlockType::Heading, "block_setext_h1_type");
        CHECK(doc.blocks[0]->level == 1, "block_setext_h1_level");
    }
    {
        Lexer l("---\ntitle: My Doc\nauthor: Aditi\n---\n# Body");
        BlockParser p(l.tokenize());
        Document doc = p.parse();
        CHECK(doc.front_matter.present, "block_front_matter_present");
        CHECK(doc.front_matter.title == "My Doc", "block_front_matter_title");
        CHECK(doc.front_matter.author == "Aditi", "block_front_matter_author");
    }
    {
        Lexer l("[^1]: This is a footnote.");
        BlockParser p(l.tokenize());
        Document doc = p.parse();
        CHECK(doc.footnotes.size() == 1, "block_footnote_def_count");
        CHECK(doc.footnotes[0]->id == "1", "block_footnote_def_id");
    }
}

// ── Inline parser tests ───────────────────────────────────────────────────
void test_inline_parser() {
    std::cout << "\n[Inline Parser]\n";

    {
        InlineParser ip("plain text");
        auto nodes = ip.parse();
        CHECK(nodes.size() == 1, "inline_plain_text_count");
        CHECK(nodes[0]->type == InlineType::Text, "inline_plain_text_type");
    }
    {
        InlineParser ip("**bold**");
        auto nodes = ip.parse();
        CHECK(nodes[0]->type == InlineType::Bold, "inline_bold_type");
        CHECK(nodes[0]->children[0]->text == "bold", "inline_bold_content");
    }
    {
        InlineParser ip("*italic*");
        auto nodes = ip.parse();
        CHECK(nodes[0]->type == InlineType::Italic, "inline_italic_type");
    }
    {
        InlineParser ip("~~strike~~");
        auto nodes = ip.parse();
        CHECK(nodes[0]->type == InlineType::Strikethrough, "inline_strikethrough_type");
    }
    {
        InlineParser ip("`code span`");
        auto nodes = ip.parse();
        CHECK(nodes[0]->type == InlineType::CodeSpan, "inline_code_span_type");
        CHECK(nodes[0]->text == "code span", "inline_code_span_content");
    }
    {
        InlineParser ip("[link text](https://example.com)");
        auto nodes = ip.parse();
        CHECK(nodes[0]->type == InlineType::Link, "inline_link_type");
        CHECK(nodes[0]->url == "https://example.com", "inline_link_url");
    }
    {
        InlineParser ip("![alt text](image.png)");
        auto nodes = ip.parse();
        CHECK(nodes[0]->type == InlineType::Image, "inline_image_type");
        CHECK(nodes[0]->url == "image.png", "inline_image_url");
        CHECK(nodes[0]->text == "alt text", "inline_image_alt");
    }
    {
        InlineParser ip("<https://example.com>");
        auto nodes = ip.parse();
        CHECK(nodes[0]->type == InlineType::Autolink, "inline_autolink_type");
    }
    {
        InlineParser ip("text with [^1] footnote ref");
        auto nodes = ip.parse();
        bool found = false;
        for (auto& n : nodes) if (n->type == InlineType::FootnoteRef) found = true;
        CHECK(found, "inline_footnote_ref_found");
    }
    {
        InlineParser ip("a **bold** and *italic* mix");
        auto nodes = ip.parse();
        bool has_bold = false, has_italic = false;
        for (auto& n : nodes) {
            if (n->type == InlineType::Bold) has_bold = true;
            if (n->type == InlineType::Italic) has_italic = true;
        }
        CHECK(has_bold && has_italic, "inline_mixed_emphasis");
    }
    {
        InlineParser ip("unclosed **bold");
        auto nodes = ip.parse(); // should not crash
        CHECK(!nodes.empty(), "inline_unclosed_emphasis_no_crash");
    }
    {
        InlineParser ip("unclosed `code");
        auto nodes = ip.parse(); // should not crash
        CHECK(!nodes.empty(), "inline_unclosed_code_no_crash");
    }
}

// ── Code generator / end-to-end tests ─────────────────────────────────────
void test_codegen() {
    std::cout << "\n[Codegen / End-to-end]\n";

    {
        std::string html = compile("# Hello World");
        CHECK(contains(html, "<h1"), "codegen_heading_tag");
        CHECK(contains(html, "Hello World"), "codegen_heading_text");
        CHECK(contains(html, "<!DOCTYPE html>"), "codegen_doctype");
    }
    {
        std::string html = compile("This has **bold** text.");
        CHECK(contains(html, "<strong>bold</strong>"), "codegen_bold_render");
    }
    {
        std::string html = compile("```js\nconsole.log(1);\n```");
        CHECK(contains(html, "language-js"), "codegen_code_lang_class");
    }
    {
        std::string html = compile("- one\n- two");
        CHECK(contains(html, "<ul>"), "codegen_unordered_list_tag");
        CHECK(contains(html, "<li>one</li>"), "codegen_list_item_render");
    }
    {
        std::string html = compile("- [x] done\n- [ ] todo");
        CHECK(contains(html, "checked"), "codegen_task_checked_attr");
        CHECK(contains(html, "task-list-item"), "codegen_task_list_class");
    }
    {
        std::string html = compile("| A | B |\n| - | - |\n| 1 | 2 |");
        CHECK(contains(html, "<table>"), "codegen_table_tag");
        CHECK(contains(html, "<th>A</th>"), "codegen_table_header");
        CHECK(contains(html, "<td>1</td>"), "codegen_table_cell");
    }
    {
        std::string html = compile("> A quote");
        CHECK(contains(html, "<blockquote>"), "codegen_blockquote_tag");
    }
    {
        std::string html = compile("---");
        CHECK(contains(html, "<hr>"), "codegen_hr_tag");
    }
    {
        std::string html = compile("<script>alert('xss')</script> & unescaped");
        // raw text in a paragraph must be HTML-escaped, not executed
        CHECK(!contains(html, "<script>alert"), "codegen_escapes_script_in_text");
    }
    {
        std::string html = compile("---\ntitle: Test\ntoc: true\n---\n# Heading One\n## Heading Two");
        CHECK(contains(html, "<title>Test</title>"), "codegen_front_matter_title");
        CHECK(contains(html, "class=\"toc\""), "codegen_toc_rendered");
    }
    {
        std::string html = compile("Para with [^1] ref.\n\n[^1]: The footnote body.");
        CHECK(contains(html, "footnote-ref"), "codegen_footnote_ref_class");
        CHECK(contains(html, "footnotes"), "codegen_footnote_section");
    }
}

// ── Fuzz / robustness tests ───────────────────────────────────────────────
void test_fuzz() {
    std::cout << "\n[Fuzz / Robustness]\n";

    std::vector<std::string> malformed_inputs = {
        "",
        "#",
        "##########",
        "```",
        "```\n```\n```",
        "[[[[[",
        "******",
        "~~~~",
        "[link](",
        "![](",
        "|||",
        "- \n- \n-",
        "[^]:",
        ">>>>>>>>",
        std::string(5000, '*'),
        "\0\0\0",
        "# \n\n\n\n\n# ",
    };

    int crash_count = 0;
    for (auto& input : malformed_inputs) {
        try {
            compile(input);
        } catch (...) {
            crash_count++;
        }
    }
    CHECK(crash_count == 0, "fuzz_no_exceptions_on_malformed_input");
}

int main() {
    std::cout << "Running md-compiler test suite...\n";

    test_lexer();
    test_block_parser();
    test_inline_parser();
    test_codegen();
    test_fuzz();

    std::cout << "\n" << tests_passed << "/" << tests_run << " tests passed.\n";

    if (failures.empty()) {
        std::cout << "\xE2\x9C\x93 All tests passed.\n";
        return 0;
    } else {
        std::cout << "\xE2\x9C\x97 " << failures.size() << " test(s) failed.\n";
        return 1;
    }
}
