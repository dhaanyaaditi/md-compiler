// src/inline_parser.cpp
#include "inline_parser.h"
#include <sstream>
#include <cctype>

InlineParser::InlineParser(std::string text) : text_(std::move(text)) {}

bool InlineParser::at_end() const { return pos_ >= text_.size(); }

char InlineParser::peek(int offset) const {
    size_t idx = pos_ + offset;
    return idx < text_.size() ? text_[idx] : '\0';
}

char InlineParser::advance() { return text_[pos_++]; }

std::shared_ptr<InlineNode> InlineParser::make_text(const std::string& s) {
    auto node = std::make_shared<InlineNode>();
    node->type = InlineType::Text;
    node->text = s;
    return node;
}

std::shared_ptr<InlineNode> InlineParser::parse_code_span() {
    // pos_ is at opening backtick
    size_t start = pos_;
    int tick_count = 0;
    while (peek() == '`') { advance(); tick_count++; }
    std::string close(tick_count, '`');
    size_t content_start = pos_;
    size_t search_pos = text_.find(close, pos_);
    if (search_pos == std::string::npos) {
        // no closing fence found; treat as literal text
        pos_ = start;
        advance();
        return make_text("`");
    }
    std::string content = text_.substr(content_start, search_pos - content_start);
    pos_ = search_pos + tick_count;
    auto node = std::make_shared<InlineNode>();
    node->type = InlineType::CodeSpan;
    node->text = content;
    return node;
}

std::shared_ptr<InlineNode> InlineParser::parse_emphasis(char marker) {
    size_t start = pos_;
    int count = 0;
    while (peek() == marker) { advance(); count++; }
    // count >= 2 => bold, count == 1 => italic (simplified CommonMark subset)
    bool bold = (count >= 2);
    std::string close(bold ? 2 : 1, marker);

    size_t search_from = pos_;
    size_t close_pos = text_.find(close, search_from);
    if (close_pos == std::string::npos) {
        pos_ = start + 1;
        return make_text(std::string(1, marker));
    }
    std::string inner = text_.substr(search_from, close_pos - search_from);
    pos_ = close_pos + close.size();

    auto node = std::make_shared<InlineNode>();
    node->type = bold ? InlineType::Bold : InlineType::Italic;
    InlineParser sub(inner);
    node->children = sub.parse();
    return node;
}

std::shared_ptr<InlineNode> InlineParser::parse_strikethrough() {
    size_t start = pos_;
    advance(); advance(); // consume ~~
    size_t close_pos = text_.find("~~", pos_);
    if (close_pos == std::string::npos) {
        pos_ = start + 1;
        return make_text("~");
    }
    std::string inner = text_.substr(pos_, close_pos - pos_);
    pos_ = close_pos + 2;
    auto node = std::make_shared<InlineNode>();
    node->type = InlineType::Strikethrough;
    InlineParser sub(inner);
    node->children = sub.parse();
    return node;
}

std::shared_ptr<InlineNode> InlineParser::parse_link_or_image(bool is_image) {
    size_t start = pos_;
    if (is_image) advance(); // consume leading !
    advance(); // consume [
    size_t text_start = pos_;
    int depth = 1;
    while (!at_end() && depth > 0) {
        if (peek() == '[') depth++;
        else if (peek() == ']') { depth--; if (depth == 0) break; }
        advance();
    }
    if (at_end()) { pos_ = start + 1; return make_text(is_image ? "!" : "["); }
    std::string label = text_.substr(text_start, pos_ - text_start);
    advance(); // consume ]

    if (peek() != '(') {
        // not a real link; backtrack to just past the bracket text
        auto node = make_text((is_image ? "![" : "[") + label + "]");
        return node;
    }
    advance(); // consume (
    size_t url_start = pos_;
    while (!at_end() && peek() != ')' && peek() != ' ') advance();
    std::string url = text_.substr(url_start, pos_ - url_start);
    std::string title;
    if (peek() == ' ') {
        advance();
        if (peek() == '"') {
            advance();
            size_t t_start = pos_;
            while (!at_end() && peek() != '"') advance();
            title = text_.substr(t_start, pos_ - t_start);
            if (!at_end()) advance();
        }
    }
    if (peek() == ')') advance();

    auto node = std::make_shared<InlineNode>();
    node->type = is_image ? InlineType::Image : InlineType::Link;
    node->url = url;
    node->title = title;
    if (is_image) {
        node->text = label; // alt text
    } else {
        InlineParser sub(label);
        node->children = sub.parse();
    }
    return node;
}

std::shared_ptr<InlineNode> InlineParser::parse_autolink() {
    size_t start = pos_;
    advance(); // consume <
    size_t url_start = pos_;
    while (!at_end() && peek() != '>' && peek() != ' ') advance();
    if (peek() != '>') { pos_ = start + 1; return make_text("<"); }
    std::string url = text_.substr(url_start, pos_ - url_start);
    advance(); // consume >
    bool looks_like_url = url.find("://") != std::string::npos ||
                          url.find('@') != std::string::npos;
    if (!looks_like_url) {
        // not an autolink — treat as raw text fallback
        return make_text("<" + url + ">");
    }
    auto node = std::make_shared<InlineNode>();
    node->type = InlineType::Autolink;
    node->url = url;
    node->text = url;
    return node;
}

std::shared_ptr<InlineNode> InlineParser::parse_footnote_ref() {
    advance(); advance(); // consume [^
    size_t id_start = pos_;
    while (!at_end() && peek() != ']') advance();
    std::string id = text_.substr(id_start, pos_ - id_start);
    if (!at_end()) advance(); // consume ]
    auto node = std::make_shared<InlineNode>();
    node->type = InlineType::FootnoteRef;
    node->text = id;
    return node;
}

std::vector<std::shared_ptr<InlineNode>> InlineParser::parse() {
    std::vector<std::shared_ptr<InlineNode>> nodes;
    std::ostringstream buf;

    auto flush = [&]() {
        if (!buf.str().empty()) {
            nodes.push_back(make_text(buf.str()));
            buf.str("");
        }
    };

    while (!at_end()) {
        char c = peek();

        if (c == '`') {
            flush();
            nodes.push_back(parse_code_span());
            continue;
        }
        if (c == '*' || c == '_') {
            flush();
            nodes.push_back(parse_emphasis(c));
            continue;
        }
        if (c == '~' && peek(1) == '~') {
            flush();
            nodes.push_back(parse_strikethrough());
            continue;
        }
        if (c == '!' && peek(1) == '[') {
            flush();
            nodes.push_back(parse_link_or_image(true));
            continue;
        }
        if (c == '[' && peek(1) == '^') {
            flush();
            nodes.push_back(parse_footnote_ref());
            continue;
        }
        if (c == '[') {
            flush();
            nodes.push_back(parse_link_or_image(false));
            continue;
        }
        if (c == '<') {
            flush();
            nodes.push_back(parse_autolink());
            continue;
        }
        if (c == '\\' && pos_ + 1 < text_.size()) {
            // escape sequence — emit next char literally
            advance();
            buf << advance();
            continue;
        }
        buf << advance();
    }
    flush();
    return nodes;
}
