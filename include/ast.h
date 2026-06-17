// include/ast.h
// AST node definitions for the Markdown -> HTML compiler.
#pragma once
#include <string>
#include <vector>
#include <memory>

enum class BlockType {
    Document,
    Heading,
    Paragraph,
    CodeBlock,
    Blockquote,
    UnorderedList,
    OrderedList,
    ListItem,
    Table,
    TableRow,
    TableCell,
    ThematicBreak,
    FootnoteDef,
    RawHtml,
};

enum class InlineType {
    Text,
    Bold,
    Italic,
    Strikethrough,
    CodeSpan,
    Link,
    Image,
    Autolink,
    FootnoteRef,
    LineBreak,
    SoftBreak,
};

struct InlineNode {
    InlineType type;
    std::string text;                          // raw text content
    std::string url;                            // for Link / Image
    std::string title;                          // optional title attr
    std::vector<std::shared_ptr<InlineNode>> children;
};

struct BlockNode {
    BlockType type;
    std::string text;                           // raw text (paragraphs, code)
    std::string lang;                            // code fence language
    int level = 0;                               // heading level 1-6
    bool ordered = false;                         // list ordering
    bool task_checked = false;                    // task list checkbox state
    bool is_task = false;
    std::string id;                               // heading anchor id
    std::vector<std::shared_ptr<InlineNode>> inlines;   // parsed inline content
    std::vector<std::shared_ptr<BlockNode>> children;   // nested blocks
};

struct FrontMatter {
    bool present = false;
    std::string title;
    std::string author;
    bool toc = false;
};

struct Document {
    FrontMatter front_matter;
    std::vector<std::shared_ptr<BlockNode>> blocks;
    std::vector<std::shared_ptr<BlockNode>> footnotes; // footnote definitions
};
