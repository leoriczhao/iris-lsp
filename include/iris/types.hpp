#pragma once

#include <string>
#include <vector>
#include <functional>
#include <memory>
#include <optional>

namespace iris {

struct Position {
    int line = 0;
    int character = 0;
};

struct Range {
    Position start, end;
};

struct Location {
    std::string uri;
    Range range;
};

enum class DiagnosticSeverity { Error = 1, Warning = 2, Information = 3, Hint = 4 };

struct Diagnostic {
    Range range;
    DiagnosticSeverity severity = DiagnosticSeverity::Error;
    std::string message;
    std::string source;
    std::string code;
};

enum class CompletionItemKind {
    Text = 1, Method = 2, Function = 3, Constructor = 4, Field = 5,
    Variable = 6, Class = 7, Interface = 8, Module = 9, Property = 10,
    Unit = 11, Value = 12, Enum = 13, Keyword = 14, Snippet = 15,
    Color = 16, File = 17, Reference = 18, Folder = 19, EnumMember = 20,
    Constant = 21, Struct = 22, Event = 23, Operator = 24, TypeParameter = 25
};

struct CompletionItem {
    std::string label;
    CompletionItemKind kind = CompletionItemKind::Text;
    std::string detail;
    std::string insertText;
    std::string documentation;
};

struct Hover {
    std::string contents;
    Range range;
};

struct TextEdit {
    Range range;
    std::string newText;
};

struct ParameterInfo {
    std::string label;
    std::string documentation;
};

struct SignatureInfo {
    std::string label;
    std::string documentation;
    std::vector<ParameterInfo> parameters;
};

struct SignatureHelp {
    std::vector<SignatureInfo> signatures;
    int activeSignature = 0;
    int activeParameter = 0;
};

enum class SymbolKind {
    File = 1, Module = 2, Namespace = 3, Package = 4, Class = 5,
    Method = 6, Property = 7, Field = 8, Constructor = 9, Enum = 10,
    Interface = 11, Function = 12, Variable = 13, Constant = 14, String = 15,
    Number = 16, Boolean = 17, Array = 18, Object = 19, Key = 20,
    Null = 21, EnumMember = 22, Struct = 23, Event = 24, Operator = 25, TypeParameter = 26
};

struct DocumentSymbol {
    std::string name;
    std::string detail;
    SymbolKind kind = SymbolKind::Variable;
    Range range;
    Range selectionRange;
    std::vector<DocumentSymbol> children;
};

struct SymbolInformation {
    std::string name;
    SymbolKind kind = SymbolKind::Variable;
    Location location;
    std::string containerName;
};

struct CodeAction {
    std::string title;
    std::string kind;
    std::vector<Diagnostic> diagnostics;
    std::vector<TextEdit> edits;
    std::string command;
};

enum class DocumentHighlightKind { Text = 1, Read = 2, Write = 3 };

struct DocumentHighlight {
    Range range;
    DocumentHighlightKind kind = DocumentHighlightKind::Text;
};

struct WorkspaceEdit {
    std::vector<std::pair<std::string, std::vector<TextEdit>>> changes;
};

// Semantic Tokens
struct SemanticTokensLegend {
    std::vector<std::string> tokenTypes;
    std::vector<std::string> tokenModifiers;
};

struct SemanticTokens {
    std::string resultId;
    std::vector<uint32_t> data;  // encoded as [deltaLine, deltaStart, length, tokenType, tokenModifiers]
};

struct SemanticTokensEdit {
    uint32_t start;
    uint32_t deleteCount;
    std::vector<uint32_t> data;
};

struct SemanticTokensDelta {
    std::string resultId;
    std::vector<SemanticTokensEdit> edits;
};

// Inlay Hints
enum class InlayHintKind { Type = 1, Parameter = 2 };

struct InlayHintLabelPart {
    std::string value;
    std::string tooltip;
    Location location;
};

struct InlayHint {
    Position position;
    std::string label;
    std::vector<InlayHintLabelPart> labelParts;
    InlayHintKind kind = InlayHintKind::Type;
    bool paddingLeft = false;
    bool paddingRight = false;
};

// Code Lens
struct CodeLens {
    Range range;
    std::string command;
    std::string title;
    std::string arguments;
};

// Folding Range
enum class FoldingRangeKind { Comment, Imports, Region };

struct FoldingRange {
    int startLine;
    int startCharacter = -1;
    int endLine;
    int endCharacter = -1;
    std::string kind;
};

// Call Hierarchy
struct CallHierarchyItem {
    std::string name;
    SymbolKind kind = SymbolKind::Function;
    std::string detail;
    std::string uri;
    Range range;
    Range selectionRange;
};

struct CallHierarchyIncomingCall {
    CallHierarchyItem from;
    std::vector<Range> fromRanges;
};

struct CallHierarchyOutgoingCall {
    CallHierarchyItem to;
    std::vector<Range> fromRanges;
};

// Type Hierarchy
struct TypeHierarchyItem {
    std::string name;
    SymbolKind kind = SymbolKind::Class;
    std::string detail;
    std::string uri;
    Range range;
    Range selectionRange;
};

using DiagnosticsCallback = std::function<void(const std::string& uri, const std::vector<Diagnostic>&)>;
using CompletionCallback = std::function<void(const std::vector<CompletionItem>&)>;
using HoverCallback = std::function<void(const Hover&)>;
using GotoCallback = std::function<void(const std::vector<Location>&)>;
using InitCallback = std::function<void(bool success)>;
using SignatureHelpCallback = std::function<void(const SignatureHelp&)>;
using DocumentSymbolCallback = std::function<void(const std::vector<DocumentSymbol>&)>;
using SymbolCallback = std::function<void(const std::vector<SymbolInformation>&)>;
using FormattingCallback = std::function<void(const std::vector<TextEdit>&)>;
using CodeActionCallback = std::function<void(const std::vector<CodeAction>&)>;
using RenameCallback = std::function<void(const WorkspaceEdit&)>;
using HighlightCallback = std::function<void(const std::vector<DocumentHighlight>&)>;
using SemanticTokensCallback = std::function<void(const SemanticTokens&)>;
using SemanticTokensDeltaCallback = std::function<void(const SemanticTokensDelta&)>;
using SemanticTokensLegendCallback = std::function<void(const SemanticTokensLegend&)>;
using InlayHintCallback = std::function<void(const std::vector<InlayHint>&)>;
using CodeLensCallback = std::function<void(const std::vector<CodeLens>&)>;
using FoldingRangeCallback = std::function<void(const std::vector<FoldingRange>&)>;
using CallHierarchyPrepareCallback = std::function<void(const std::vector<CallHierarchyItem>&)>;
using CallHierarchyIncomingCallback = std::function<void(const std::vector<CallHierarchyIncomingCall>&)>;
using CallHierarchyOutgoingCallback = std::function<void(const std::vector<CallHierarchyOutgoingCall>&)>;
using TypeHierarchyPrepareCallback = std::function<void(const std::vector<TypeHierarchyItem>&)>;
using TypeHierarchyCallback = std::function<void(const std::vector<TypeHierarchyItem>&)>;
using PrepareRenameCallback = std::function<void(const Range&, const std::string& placeholder)>;
using ErrorCallback = std::function<void(int code, const std::string& message)>;

struct IEditor {
    virtual ~IEditor() = default;
    virtual std::string get_text() = 0;
    virtual std::string get_uri() = 0;
    virtual std::string get_language_id() = 0;
    virtual Position get_cursor_position() = 0;
    
    virtual void on_diagnostics(const std::vector<Diagnostic>& diags) = 0;
    virtual void on_completion(const std::vector<CompletionItem>& items) = 0;
    virtual void on_hover(const Hover& hover) = 0;
    virtual void on_goto(const Location& loc) = 0;
};

}
