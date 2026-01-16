#pragma once

#include "types.hpp"
#include <string>
#include <memory>
#include <functional>

namespace iris {

class Client {
public:
    struct Options {
        std::string server_command;
        std::string root_uri;
        std::string language_id;
        bool auto_start = true;
    };
    
    static std::unique_ptr<Client> create(const Options& opts);
    
    virtual ~Client() = default;
    
    virtual void start() = 0;
    virtual void stop() = 0;
    virtual bool is_running() const = 0;
    
    virtual void open_document(const std::string& uri, const std::string& text) = 0;
    virtual void change_document(const std::string& uri, const std::string& text, int version) = 0;
    virtual void save_document(const std::string& uri) = 0;
    virtual void close_document(const std::string& uri) = 0;
    
    virtual void request_completion(const std::string& uri, Position pos, CompletionCallback cb) = 0;
    virtual void request_hover(const std::string& uri, Position pos, HoverCallback cb) = 0;
    virtual void request_definition(const std::string& uri, Position pos, GotoCallback cb) = 0;
    virtual void request_declaration(const std::string& uri, Position pos, GotoCallback cb) = 0;
    virtual void request_type_definition(const std::string& uri, Position pos, GotoCallback cb) = 0;
    virtual void request_implementation(const std::string& uri, Position pos, GotoCallback cb) = 0;
    virtual void request_references(const std::string& uri, Position pos, GotoCallback cb) = 0;
    virtual void request_signature_help(const std::string& uri, Position pos, SignatureHelpCallback cb) = 0;
    virtual void request_document_symbol(const std::string& uri, DocumentSymbolCallback cb) = 0;
    virtual void request_workspace_symbol(const std::string& query, SymbolCallback cb) = 0;
    virtual void request_formatting(const std::string& uri, FormattingCallback cb) = 0;
    virtual void request_range_formatting(const std::string& uri, Range range, FormattingCallback cb) = 0;
    virtual void request_rename(const std::string& uri, Position pos, const std::string& newName, RenameCallback cb) = 0;
    virtual void request_code_action(const std::string& uri, Range range, CodeActionCallback cb) = 0;
    virtual void request_document_highlight(const std::string& uri, Position pos, HighlightCallback cb) = 0;
    
    virtual void request_semantic_tokens(const std::string& uri, SemanticTokensCallback cb) = 0;
    virtual void request_semantic_tokens_delta(const std::string& uri, const std::string& previousResultId, SemanticTokensDeltaCallback cb) = 0;
    virtual void request_inlay_hint(const std::string& uri, Range range, InlayHintCallback cb) = 0;
    virtual void request_code_lens(const std::string& uri, CodeLensCallback cb) = 0;
    virtual void request_folding_range(const std::string& uri, FoldingRangeCallback cb) = 0;
    virtual void request_call_hierarchy_prepare(const std::string& uri, Position pos, CallHierarchyPrepareCallback cb) = 0;
    virtual void request_call_hierarchy_incoming(const CallHierarchyItem& item, CallHierarchyIncomingCallback cb) = 0;
    virtual void request_call_hierarchy_outgoing(const CallHierarchyItem& item, CallHierarchyOutgoingCallback cb) = 0;
    virtual void request_type_hierarchy_prepare(const std::string& uri, Position pos, TypeHierarchyPrepareCallback cb) = 0;
    virtual void request_type_hierarchy_supertypes(const TypeHierarchyItem& item, TypeHierarchyCallback cb) = 0;
    virtual void request_type_hierarchy_subtypes(const TypeHierarchyItem& item, TypeHierarchyCallback cb) = 0;
    virtual void request_prepare_rename(const std::string& uri, Position pos, PrepareRenameCallback cb) = 0;
    virtual void cancel_request(int64_t id) = 0;
    
    virtual void execute_command(const std::string& command, const std::string& arguments) = 0;
    virtual void did_change_configuration(const std::string& settings) = 0;
    
    virtual void on_diagnostics(DiagnosticsCallback cb) = 0;
    virtual void on_initialized(InitCallback cb) = 0;
    virtual void on_error(ErrorCallback cb) = 0;
    
    enum class Capability {
        Completion, Hover, Definition, Declaration, TypeDefinition, Implementation,
        References, DocumentHighlight, DocumentSymbol, WorkspaceSymbol,
        CodeAction, CodeLens, Formatting, RangeFormatting, Rename, PrepareRename,
        FoldingRange, SemanticTokens, InlayHint, CallHierarchy, TypeHierarchy
    };
    virtual bool has(Capability cap) const = 0;
};

struct ServerInfo {
    std::string command;
    std::string language_id;
};

const ServerInfo* find_server(const std::string& filename);
void register_server(const std::string& extension, const ServerInfo& info);

}
