// src/codegen.cpp
#include "codegen.h"
#include "inline_parser.h"
#include <algorithm>
#include <cctype>

CodeGenerator::CodeGenerator(const Document& doc) : doc_(doc) {}

std::string CodeGenerator::escape_html(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            default:  out += c;
        }
    }
    return out;
}

// Returns true if a raw-HTML passthrough line opens with a tag that should
// never be emitted verbatim into the page (script execution, style/iframe
// injection, embedded objects). Comparison is case-insensitive and tolerant
// of a leading '<' followed directly by the tag name, optional '/' for a
// closing tag, and either '>', whitespace, or end-of-string after the name
// (so "<script>" and "<scriptx>" are told apart).
bool CodeGenerator::is_dangerous_html_tag(const std::string& raw_line) {
    static const char* kDangerousTags[] = {
        "script", "style", "iframe", "object", "embed"
    };

    size_t i = 0;
    while (i < raw_line.size() && isspace(static_cast<unsigned char>(raw_line[i]))) ++i;
    if (i >= raw_line.size() || raw_line[i] != '<') return false;
    ++i;
    if (i < raw_line.size() && raw_line[i] == '/') ++i;  // closing tag, e.g. </script>

    size_t name_start = i;
    while (i < raw_line.size() && isalpha(static_cast<unsigned char>(raw_line[i]))) ++i;
    std::string tag = raw_line.substr(name_start, i - name_start);
    std::transform(tag.begin(), tag.end(), tag.begin(),
                    [](unsigned char c) { return std::tolower(c); });

    for (const char* dangerous : kDangerousTags) {
        if (tag == dangerous) return true;
    }
    return false;
}

std::string CodeGenerator::escape_attr(const std::string& s) {
    std::string out = escape_html(s);
    std::string out2;
    out2.reserve(out.size());
    for (char c : out) {
        if (c == '"') out2 += "&quot;";
        else out2 += c;
    }
    return out2;
}

void CodeGenerator::emit_html_head() {
    out_ << "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n";
    out_ << "  <meta charset=\"UTF-8\">\n";
    out_ << "  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n";
    if (doc_.front_matter.present && !doc_.front_matter.title.empty()) {
        out_ << "  <title>" << escape_html(doc_.front_matter.title) << "</title>\n";
    } else {
        out_ << "  <title>Document</title>\n";
    }
    if (doc_.front_matter.present && !doc_.front_matter.author.empty()) {
        out_ << "  <meta name=\"author\" content=\"" << escape_attr(doc_.front_matter.author) << "\">\n";
    }
    out_ << "  <link rel=\"stylesheet\" href=\"https://cdnjs.cloudflare.com/ajax/libs/prism/1.29.0/themes/prism.min.css\">\n";
    out_ << "  <style>\n"
            "    body { font-family: -apple-system, sans-serif; max-width: 760px; margin: 2rem auto; padding: 0 1rem; line-height: 1.6; color: #1a1a1a; }\n"
            "    table { border-collapse: collapse; width: 100%; }\n"
            "    th, td { border: 1px solid #ddd; padding: 8px 12px; text-align: left; }\n"
            "    th { background: #f5f5f5; }\n"
            "    blockquote { border-left: 4px solid #ddd; margin-left: 0; padding-left: 1rem; color: #555; }\n"
            "    code { background: #f5f5f5; padding: 0.15em 0.4em; border-radius: 4px; }\n"
            "    pre code { display: block; padding: 1rem; overflow-x: auto; }\n"
            "    .task-list-item { list-style: none; }\n"
            "    a.footnote-ref { font-size: 0.75em; vertical-align: super; }\n"
            "  </style>\n";
    out_ << "</head>\n<body>\n";
}

void CodeGenerator::emit_html_tail() {
    out_ << "  <script src=\"https://cdnjs.cloudflare.com/ajax/libs/prism/1.29.0/prism.min.js\"></script>\n";
    out_ << "</body>\n</html>\n";
}

void CodeGenerator::emit_toc() {
    out_ << "  <nav class=\"toc\">\n    <ul>\n";
    for (auto& b : doc_.blocks) {
        if (b->type == BlockType::Heading && b->level <= 3) {
            out_ << "      <li><a href=\"#" << b->id << "\">" << escape_html(b->text) << "</a></li>\n";
        }
    }
    out_ << "    </ul>\n  </nav>\n";
}

void CodeGenerator::emit_inline(const std::shared_ptr<InlineNode>& node) {
    switch (node->type) {
        case InlineType::Text:
            out_ << escape_html(node->text);
            break;
        case InlineType::Bold:
            out_ << "<strong>"; emit_inlines(node->children); out_ << "</strong>";
            break;
        case InlineType::Italic:
            out_ << "<em>"; emit_inlines(node->children); out_ << "</em>";
            break;
        case InlineType::Strikethrough:
            out_ << "<del>"; emit_inlines(node->children); out_ << "</del>";
            break;
        case InlineType::CodeSpan:
            out_ << "<code>" << escape_html(node->text) << "</code>";
            break;
        case InlineType::Link:
            out_ << "<a href=\"" << escape_attr(node->url) << "\"";
            if (!node->title.empty()) out_ << " title=\"" << escape_attr(node->title) << "\"";
            out_ << ">"; emit_inlines(node->children); out_ << "</a>";
            break;
        case InlineType::Image:
            out_ << "<img src=\"" << escape_attr(node->url) << "\" alt=\""
                 << escape_attr(node->text) << "\"";
            if (!node->title.empty()) out_ << " title=\"" << escape_attr(node->title) << "\"";
            out_ << ">";
            break;
        case InlineType::Autolink:
            out_ << "<a href=\"" << escape_attr(node->url) << "\">" << escape_html(node->text) << "</a>";
            break;
        case InlineType::FootnoteRef:
            out_ << "<a class=\"footnote-ref\" href=\"#fn-" << escape_attr(node->text)
                 << "\" id=\"fnref-" << escape_attr(node->text) << "\">["
                 << escape_html(node->text) << "]</a>";
            break;
        case InlineType::LineBreak:
            out_ << "<br>\n";
            break;
        case InlineType::SoftBreak:
            out_ << "\n";
            break;
    }
}

void CodeGenerator::emit_inlines(const std::vector<std::shared_ptr<InlineNode>>& nodes) {
    for (auto& n : nodes) emit_inline(n);
}

void CodeGenerator::emit_block(const std::shared_ptr<BlockNode>& node) {
    switch (node->type) {
        case BlockType::Heading: {
            int lvl = std::clamp(node->level, 1, 6);
            out_ << "  <h" << lvl << " id=\"" << node->id << "\">";
            InlineParser ip(node->text);
            emit_inlines(ip.parse());
            out_ << "</h" << lvl << ">\n";
            break;
        }
        case BlockType::Paragraph: {
            out_ << "  <p>";
            InlineParser ip(node->text);
            emit_inlines(ip.parse());
            out_ << "</p>\n";
            break;
        }
        case BlockType::CodeBlock: {
            out_ << "  <pre><code";
            if (!node->lang.empty()) out_ << " class=\"language-" << escape_attr(node->lang) << "\"";
            out_ << ">" << escape_html(node->text) << "</code></pre>\n";
            break;
        }
        case BlockType::Blockquote: {
            out_ << "  <blockquote>\n";
            for (auto& c : node->children) emit_block(c);
            out_ << "  </blockquote>\n";
            break;
        }
        case BlockType::UnorderedList:
        case BlockType::OrderedList: {
            std::string tag = node->ordered ? "ol" : "ul";
            out_ << "  <" << tag << ">\n";
            for (auto& item : node->children) {
                if (item->is_task) {
                    out_ << "    <li class=\"task-list-item\"><input type=\"checkbox\" disabled";
                    if (item->task_checked) out_ << " checked";
                    out_ << "> ";
                    InlineParser ip(item->text);
                    emit_inlines(ip.parse());
                    out_ << "</li>\n";
                } else {
                    out_ << "    <li>";
                    InlineParser ip(item->text);
                    emit_inlines(ip.parse());
                    out_ << "</li>\n";
                }
            }
            out_ << "  </" << tag << ">\n";
            break;
        }
        case BlockType::Table: {
            out_ << "  <table>\n";
            bool first = true;
            for (auto& row : node->children) {
                bool header_row = first && !row->children.empty() && row->children[0]->level == 1;
                out_ << "    <tr>";
                for (auto& cell : row->children) {
                    std::string tag = header_row ? "th" : "td";
                    out_ << "<" << tag << ">";
                    InlineParser ip(cell->text);
                    emit_inlines(ip.parse());
                    out_ << "</" << tag << ">";
                }
                out_ << "</tr>\n";
                first = false;
            }
            out_ << "  </table>\n";
            break;
        }
        case BlockType::ThematicBreak:
            out_ << "  <hr>\n";
            break;
        case BlockType::RawHtml:
            if (is_dangerous_html_tag(node->text)) {
                // Never emit script/style/iframe/object/embed verbatim —
                // escape so the tag shows as text instead of executing.
                out_ << "  " << escape_html(node->text) << "\n";
            } else {
                out_ << "  " << node->text << "\n";
            }
            break;
        default:
            break;
    }
}

void CodeGenerator::emit_footnotes() {
    if (doc_.footnotes.empty()) return;
    out_ << "  <hr>\n  <section class=\"footnotes\">\n    <ol>\n";
    for (auto& fn : doc_.footnotes) {
        out_ << "      <li id=\"fn-" << escape_attr(fn->id) << "\">";
        InlineParser ip(fn->text);
        emit_inlines(ip.parse());
        out_ << " <a href=\"#fnref-" << escape_attr(fn->id) << "\">&#8617;</a></li>\n";
    }
    out_ << "    </ol>\n  </section>\n";
}

std::string CodeGenerator::generate() {
    out_.str("");
    emit_html_head();
    if (doc_.front_matter.present && doc_.front_matter.toc) {
        emit_toc();
    }
    for (auto& b : doc_.blocks) emit_block(b);
    emit_footnotes();
    emit_html_tail();
    return out_.str();
}
