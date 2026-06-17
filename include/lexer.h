// include/lexer.h
// Line classifier for the block-level lexer.
#pragma once
#include <string>
#include <vector>

enum class LineType {
    Blank,
    Heading,         // # ## ### etc.
    SetextH1,        // === underline
    SetextH2,        // --- underline
    FenceOpen,       // ``` or ~~~
    FenceClose,
    Blockquote,      // >
    UnorderedItem,   // -, *, +
    OrderedItem,     // 1.
    TableRow,        // | a | b |
    TableSep,        // | --- | --- |
    ThematicBreak,   // ---, ***, ___
    FootnoteDef,     // [^id]:
    Html,
    Text,
};

struct Line {
    std::string raw;
    std::string content;   // raw with leading indent stripped
    LineType type;
    int indent = 0;        // leading whitespace count
    int heading_level = 0; // for Heading
    bool ordered = false;  // for list items
    long long order_num = 0;
    bool is_task = false;
    bool task_checked = false;
    std::string fence_lang; // for FenceOpen
    char fence_char = '`';
    int fence_len = 0;
};

class Lexer {
public:
    explicit Lexer(const std::string& source);
    std::vector<Line> tokenize();

private:
    std::string source_;
    Line classify(const std::string& raw) const;
    static bool is_thematic_break(const std::string& s);
    static bool is_setext_underline(const std::string& s, char& which);
};
