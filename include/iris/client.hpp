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
    virtual void request_references(const std::string& uri, Position pos, GotoCallback cb) = 0;
    virtual void request_signature_help(const std::string& uri, Position pos, SignatureHelpCallback cb) = 0;
    virtual void request_document_symbol(const std::string& uri, DocumentSymbolCallback cb) = 0;
    virtual void request_workspace_symbol(const std::string& query, SymbolCallback cb) = 0;
    virtual void request_formatting(const std::string& uri, FormattingCallback cb) = 0;
    virtual void request_range_formatting(const std::string& uri, Range range, FormattingCallback cb) = 0;
    virtual void request_rename(const std::string& uri, Position pos, const std::string& newName, RenameCallback cb) = 0;
    virtual void request_code_action(const std::string& uri, Range range, CodeActionCallback cb) = 0;
    virtual void request_document_highlight(const std::string& uri, Position pos, HighlightCallback cb) = 0;
    
    virtual void on_diagnostics(DiagnosticsCallback cb) = 0;
    virtual void on_initialized(InitCallback cb) = 0;
};

struct ServerInfo {
    std::string command;
    std::string language_id;
};

const ServerInfo* find_server(const std::string& filename);
void register_server(const std::string& extension, const ServerInfo& info);

}
