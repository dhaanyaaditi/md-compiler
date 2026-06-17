// include/codegen.h
// Walks the AST and emits HTML5.
#pragma once
#include "ast.h"
#include <string>
#include <sstream>

class CodeGenerator {
public:
    explicit CodeGenerator(const Document& doc);
    std::string generate();

private:
    const Document& doc_;
    std::ostringstream out_;

    void emit_html_head();
    void emit_html_tail();
    void emit_toc();
    void emit_block(const std::shared_ptr<BlockNode>& node);
    void emit_inline(const std::shared_ptr<InlineNode>& node);
    void emit_inlines(const std::vector<std::shared_ptr<InlineNode>>& nodes);
    void emit_footnotes();
    static std::string escape_html(const std::string& s);
    static std::string escape_attr(const std::string& s);
    static bool is_dangerous_html_tag(const std::string& raw_line);
};
