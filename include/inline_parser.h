// include/inline_parser.h
// Parses inline spans within block text: bold, italic, code, links, etc.
#pragma once
#include "ast.h"
#include <vector>
#include <memory>
#include <string>

class InlineParser {
public:
    explicit InlineParser(std::string text);
    std::vector<std::shared_ptr<InlineNode>> parse();

private:
    std::string text_;
    size_t pos_ = 0;

    bool at_end() const;
    char peek(int offset = 0) const;
    char advance();

    std::shared_ptr<InlineNode> parse_code_span();
    std::shared_ptr<InlineNode> parse_emphasis(char marker);
    std::shared_ptr<InlineNode> parse_strikethrough();
    std::shared_ptr<InlineNode> parse_link_or_image(bool is_image);
    std::shared_ptr<InlineNode> parse_autolink();
    std::shared_ptr<InlineNode> parse_footnote_ref();
    std::shared_ptr<InlineNode> make_text(const std::string& s);
};
