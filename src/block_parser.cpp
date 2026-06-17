// src/block_parser.cpp
#include "block_parser.h"
#include <sstream>
#include <algorithm>
#include <cctype>

BlockParser::BlockParser(std::vector<Line> lines) : lines_(std::move(lines)) {}

bool BlockParser::at_end() const { return pos_ >= lines_.size(); }

const Line& BlockParser::peek(int offset) const {
    static Line blank_sentinel{};
    size_t idx = pos_ + offset;
    if (idx >= lines_.size()) {
        return blank_sentinel;
    }
    return lines_[idx];
}

const Line& BlockParser::advance() {
    const Line& l = lines_[pos_];
    pos_++;
    return l;
}

void BlockParser::parse_front_matter(Document& doc) {
    if (lines_.empty() || lines_[0].content != "---") return;
    size_t i = 1;
    std::string title, author;
    bool toc = false;
    while (i < lines_.size() && lines_[i].content != "---") {
        const std::string& c = lines_[i].content;
        size_t colon = c.find(':');
        if (colon != std::string::npos) {
            std::string key = c.substr(0, colon);
            std::string val = c.substr(colon + 1);
            // trim
            auto trim = [](std::string s) {
                size_t a = s.find_first_not_of(" \t");
                size_t b = s.find_last_not_of(" \t");
                if (a == std::string::npos) return std::string();
                return s.substr(a, b - a + 1);
            };
            key = trim(key);
            val = trim(val);
            if (key == "title") title = val;
            else if (key == "author") author = val;
            else if (key == "toc") toc = (val == "true");
        }
        i++;
    }
    if (i < lines_.size()) {
        doc.front_matter.present = true;
        doc.front_matter.title = title;
        doc.front_matter.author = author;
        doc.front_matter.toc = toc;
        pos_ = i + 1; // skip past closing ---
    }
}

void BlockParser::slugify_heading(BlockNode& node) {
    std::string slug;
    for (char c : node.text) {
        if (std::isalnum(static_cast<unsigned char>(c))) {
            slug += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        } else if (c == ' ' || c == '-') {
            if (!slug.empty() && slug.back() != '-') slug += '-';
        }
    }
    while (!slug.empty() && slug.back() == '-') slug.pop_back();
    node.id = slug;
}

Document BlockParser::parse() {
    Document doc;
    parse_front_matter(doc);

    while (!at_end()) {
        if (peek().type == LineType::Blank) { advance(); continue; }

        if (peek().type == LineType::FootnoteDef) {
            doc.footnotes.push_back(parse_footnote_def());
            continue;
        }

        auto block = parse_block();
        if (block) doc.blocks.push_back(block);
    }
    return doc;
}

std::shared_ptr<BlockNode> BlockParser::parse_block() {
    const Line& l = peek();
    switch (l.type) {
        case LineType::Heading:        return parse_heading();
        case LineType::FenceOpen:      return parse_code_block();
        case LineType::Blockquote:     return parse_blockquote();
        case LineType::UnorderedItem:  return parse_list(false);
        case LineType::OrderedItem:    return parse_list(true);
        case LineType::TableRow:       return parse_table();
        case LineType::ThematicBreak: {
            advance();
            auto node = std::make_shared<BlockNode>();
            node->type = BlockType::ThematicBreak;
            return node;
        }
        case LineType::Html: {
            auto node = std::make_shared<BlockNode>();
            node->type = BlockType::RawHtml;
            node->text = advance().raw;
            return node;
        }
        default:
            return parse_paragraph_or_setext();
    }
}

std::shared_ptr<BlockNode> BlockParser::parse_heading() {
    const Line& l = advance();
    auto node = std::make_shared<BlockNode>();
    node->type = BlockType::Heading;
    node->level = l.heading_level;
    node->text = l.content;
    slugify_heading(*node);
    return node;
}

std::shared_ptr<BlockNode> BlockParser::parse_paragraph_or_setext() {
    std::ostringstream text;
    bool first = true;
    while (!at_end()) {
        LineType t = peek().type;
        if (t == LineType::Blank || t == LineType::Heading ||
            t == LineType::FenceOpen || t == LineType::Blockquote ||
            t == LineType::UnorderedItem || t == LineType::OrderedItem ||
            t == LineType::ThematicBreak || t == LineType::Html ||
            t == LineType::TableRow) {
            break;
        }
        if (t == LineType::SetextH1 || t == LineType::SetextH2) {
            if (first) { advance(); continue; } // stray underline with no text above; skip
            advance();
            auto node = std::make_shared<BlockNode>();
            node->type = BlockType::Heading;
            node->level = (t == LineType::SetextH1) ? 1 : 2;
            node->text = text.str();
            slugify_heading(*node);
            return node;
        }
        if (!first) text << "\n";
        text << advance().content;
        first = false;
    }
    auto node = std::make_shared<BlockNode>();
    node->type = BlockType::Paragraph;
    node->text = text.str();
    return node;
}

std::shared_ptr<BlockNode> BlockParser::parse_code_block() {
    const Line& open = advance();
    auto node = std::make_shared<BlockNode>();
    node->type = BlockType::CodeBlock;
    node->lang = open.fence_lang;
    std::ostringstream body;
    bool first = true;
    while (!at_end() && peek().type != LineType::FenceClose) {
        if (peek().type == LineType::FenceOpen &&
            peek().fence_char == open.fence_char &&
            peek().fence_len >= open.fence_len) {
            advance(); // closing fence
            node->text = body.str();
            return node;
        }
        if (!first) body << "\n";
        body << advance().raw;
        first = false;
    }
    node->text = body.str();
    return node;
}

std::shared_ptr<BlockNode> BlockParser::parse_blockquote() {
    auto node = std::make_shared<BlockNode>();
    node->type = BlockType::Blockquote;

    // Collect the de-quoted text content of each consecutive blockquote line.
    std::ostringstream inner_source;
    bool first = true;
    while (!at_end() && peek().type == LineType::Blockquote) {
        if (!first) inner_source << "\n";
        inner_source << advance().content;
        first = false;
    }

    // Re-lex the stripped content from scratch so nested constructs
    // (paragraphs, lists, nested blockquotes, etc.) get correctly
    // re-classified rather than inheriting the stale Blockquote tag,
    // which previously caused infinite recursion.
    Lexer sub_lexer(inner_source.str());
    std::vector<Line> inner = sub_lexer.tokenize();

    BlockParser sub(inner);
    Document subdoc = sub.parse();
    node->children = subdoc.blocks;
    return node;
}

std::shared_ptr<BlockNode> BlockParser::parse_list(bool ordered) {
    auto list = std::make_shared<BlockNode>();
    list->type = ordered ? BlockType::OrderedList : BlockType::UnorderedList;
    list->ordered = ordered;

    LineType item_type = ordered ? LineType::OrderedItem : LineType::UnorderedItem;

    while (!at_end() && peek().type == item_type) {
        const Line& l = advance();
        auto item = std::make_shared<BlockNode>();
        item->type = BlockType::ListItem;
        item->is_task = l.is_task;
        item->task_checked = l.task_checked;

        std::ostringstream text;
        text << l.content;

        // continuation lines: indented text belonging to this item
        while (!at_end() && peek().type == LineType::Text && peek().indent > 0) {
            text << " " << advance().content;
        }

        item->text = text.str();
        list->children.push_back(item);
    }
    return list;
}

std::shared_ptr<BlockNode> BlockParser::parse_table() {
    auto table = std::make_shared<BlockNode>();
    table->type = BlockType::Table;

    auto split_row = [](const std::string& raw) {
        std::vector<std::string> cells;
        std::string s = raw;
        size_t a = s.find_first_not_of(" \t");
        size_t b = s.find_last_not_of(" \t");
        if (a == std::string::npos) return cells;
        s = s.substr(a, b - a + 1);
        if (!s.empty() && s.front() == '|') s = s.substr(1);
        if (!s.empty() && s.back() == '|') s.pop_back();
        std::ostringstream cur;
        for (char c : s) {
            if (c == '|') { cells.push_back(cur.str()); cur.str(""); }
            else cur << c;
        }
        cells.push_back(cur.str());
        for (auto& c : cells) {
            size_t x = c.find_first_not_of(" \t");
            size_t y = c.find_last_not_of(" \t");
            c = (x == std::string::npos) ? "" : c.substr(x, y - x + 1);
        }
        return cells;
    };

    // header row
    if (peek().type != LineType::TableRow) return table;
    auto header_cells = split_row(advance().content);
    auto header = std::make_shared<BlockNode>();
    header->type = BlockType::TableRow;
    for (auto& hc : header_cells) {
        auto cell = std::make_shared<BlockNode>();
        cell->type = BlockType::TableCell;
        cell->text = hc;
        cell->level = 1; // mark as header cell
        header->children.push_back(cell);
    }
    table->children.push_back(header);

    // separator row (consume and discard, just validates table syntax)
    if (!at_end() && peek().type == LineType::TableSep) advance();

    // body rows
    while (!at_end() && peek().type == LineType::TableRow) {
        auto cells = split_row(advance().content);
        auto row = std::make_shared<BlockNode>();
        row->type = BlockType::TableRow;
        for (auto& c : cells) {
            auto cell = std::make_shared<BlockNode>();
            cell->type = BlockType::TableCell;
            cell->text = c;
            row->children.push_back(cell);
        }
        table->children.push_back(row);
    }
    return table;
}

std::shared_ptr<BlockNode> BlockParser::parse_footnote_def() {
    const Line& l = advance();
    auto node = std::make_shared<BlockNode>();
    node->type = BlockType::FootnoteDef;
    size_t close = l.raw.find("]:");
    std::string id = l.raw.substr(2, close - 2);
    std::string text = (close + 2 < l.raw.size()) ? l.raw.substr(close + 2) : "";
    size_t a = text.find_first_not_of(" \t");
    node->id = id;
    node->text = (a == std::string::npos) ? "" : text.substr(a);
    return node;
}
