// include/block_parser.h
// Recursive descent block parser. Lines -> AST.
#pragma once
#include "ast.h"
#include "lexer.h"
#include <vector>
#include <memory>

class BlockParser {
public:
    explicit BlockParser(std::vector<Line> lines);
    Document parse();

private:
    std::vector<Line> lines_;
    size_t pos_ = 0;

    bool at_end() const;
    const Line& peek(int offset = 0) const;
    const Line& advance();

    void parse_front_matter(Document& doc);
    std::shared_ptr<BlockNode> parse_block();
    std::shared_ptr<BlockNode> parse_heading();
    std::shared_ptr<BlockNode> parse_paragraph_or_setext();
    std::shared_ptr<BlockNode> parse_code_block();
    std::shared_ptr<BlockNode> parse_blockquote();
    std::shared_ptr<BlockNode> parse_list(bool ordered);
    std::shared_ptr<BlockNode> parse_table();
    std::shared_ptr<BlockNode> parse_footnote_def();
    void slugify_heading(BlockNode& node);
};
