#include <iris/client.hpp>
#include <iris/json.hpp>
#include <unistd.h>
#include <signal.h>
#include <cstring>
#include <cstdio>
#include <thread>
#include <mutex>
#include <atomic>
#include <unordered_map>

namespace iris {

using json = nlohmann::json;

static std::unordered_map<std::string, ServerInfo> g_servers;

const ServerInfo* find_server(const std::string& filename) {
    auto dot = filename.rfind('.');
    if (dot == std::string::npos) return nullptr;
    auto it = g_servers.find(filename.substr(dot));
    return it != g_servers.end() ? &it->second : nullptr;
}

void register_server(const std::string& ext, const ServerInfo& info) {
    g_servers[ext] = info;
}

class ClientImpl : public Client {
    FILE* to_server = nullptr;
    FILE* from_server = nullptr;
    pid_t pid = 0;
    
    std::atomic<int64_t> next_id{1};
    std::unordered_map<int64_t, std::function<void(const json&)>> pending;
    std::mutex mtx;
    std::thread reader;
    std::atomic<bool> running{false};
    
    DiagnosticsCallback diag_cb;
    InitCallback init_cb;
    ErrorCallback error_cb;
    std::string lang_id;
    std::string root;
    int doc_version = 0;
    
    std::unordered_map<int, bool> caps;
    
    void send(const std::string& data) {
        fprintf(to_server, "Content-Length: %zu\r\n\r\n%s", data.size(), data.c_str());
        fflush(to_server);
    }
    
    std::string receive() {
        char line[256];
        int len = 0;
        while (fgets(line, sizeof(line), from_server)) {
            if (strncmp(line, "Content-Length:", 15) == 0) len = atoi(line + 15);
            if (strcmp(line, "\r\n") == 0 || strcmp(line, "\n") == 0) break;
        }
        if (len <= 0) return "";
        std::string body(len, '\0');
        fread(&body[0], 1, len, from_server);
        return body;
    }
    
    void reader_loop() {
        while (running && to_server) {
            std::string msg = receive();
            if (msg.empty()) continue;
            
            try {
                auto j = json::parse(msg);
                if (j.contains("id") && (j.contains("result") || j.contains("error"))) {
                    int64_t id = j["id"].get<int64_t>();
                    if (j.contains("error") && error_cb) {
                        int code = j["error"]["code"].get<int>();
                        std::string message = j["error"]["message"].get<std::string>();
                        error_cb(code, message);
                    }
                    std::lock_guard<std::mutex> lock(mtx);
                    if (pending.count(id)) {
                        pending[id](j.contains("result") ? j["result"] : json(nullptr));
                        pending.erase(id);
                    }
                } else if (j.contains("method") && !j.contains("id")) {
                    auto method = j["method"].get<std::string>();
                    if (method == "textDocument/publishDiagnostics" && diag_cb) {
                        auto& params = j["params"];
                        std::string uri = params["uri"].get<std::string>();
                        std::vector<Diagnostic> diags;
                        for (auto& d : params["diagnostics"]) {
                            Diagnostic diag;
                            auto& r = d["range"];
                            diag.range.start = {r["start"]["line"].get<int>(), r["start"]["character"].get<int>()};
                            diag.range.end = {r["end"]["line"].get<int>(), r["end"]["character"].get<int>()};
                            if (d.contains("severity")) diag.severity = (DiagnosticSeverity)d["severity"].get<int>();
                            diag.message = d["message"].get<std::string>();
                            if (d.contains("source")) diag.source = d["source"].get<std::string>();
                            if (d.contains("code")) {
                                if (d["code"].is_string()) diag.code = d["code"].get<std::string>();
                                else if (d["code"].is_number()) diag.code = std::to_string(d["code"].get<int>());
                            }
                            diags.push_back(diag);
                        }
                        diag_cb(uri, diags);
                    }
                }
            } catch (...) {}
        }
    }
    
    int64_t request(const std::string& method, const json& params, std::function<void(const json&)> cb) {
        int64_t id = next_id++;
        json msg = {{"jsonrpc", "2.0"}, {"id", id}, {"method", method}, {"params", params}};
        {
            std::lock_guard<std::mutex> lock(mtx);
            pending[id] = std::move(cb);
        }
        send(msg.dump());
        return id;
    }
    
    void notify(const std::string& method, const json& params) {
        json msg = {{"jsonrpc", "2.0"}, {"method", method}, {"params", params}};
        send(msg.dump());
    }
    
    json make_text_doc(const std::string& uri) {
        return {{"uri", uri}};
    }
    
    json make_position(Position pos) {
        return {{"line", pos.line}, {"character", pos.character}};
    }
    
    json make_range(Range r) {
        return {{"start", make_position(r.start)}, {"end", make_position(r.end)}};
    }
    
    Range parse_range(const json& r) {
        return {{r["start"]["line"].get<int>(), r["start"]["character"].get<int>()},
                {r["end"]["line"].get<int>(), r["end"]["character"].get<int>()}};
    }
    
    Location parse_location(const json& v) {
        return {v["uri"].get<std::string>(), parse_range(v["range"])};
    }

public:
    ClientImpl(const Options& opts) : lang_id(opts.language_id), root(opts.root_uri) {
        int to_child[2], from_child[2];
        pipe(to_child);
        pipe(from_child);
        
        pid = fork();
        if (pid == 0) {
            dup2(to_child[0], STDIN_FILENO);
            dup2(from_child[1], STDOUT_FILENO);
            close(to_child[1]);
            close(from_child[0]);
            execlp("/bin/sh", "sh", "-c", opts.server_command.c_str(), nullptr);
            _exit(1);
        }
        close(to_child[0]);
        close(from_child[1]);
        to_server = fdopen(to_child[1], "w");
        from_server = fdopen(from_child[0], "r");
        
        if (opts.auto_start) start();
    }
    
    ~ClientImpl() override { stop(); }
    
    void start() override {
        if (running) return;
        running = true;
        reader = std::thread(&ClientImpl::reader_loop, this);
        
        json params = {
            {"processId", getpid()},
            {"rootUri", root},
            {"capabilities", {{"textDocument", json::object()}}}
        };
        
        request("initialize", params, [this](const json& result) {
            if (!result.is_null() && result.contains("capabilities")) {
                auto& c = result["capabilities"];
                caps[(int)Capability::Completion] = c.contains("completionProvider");
                caps[(int)Capability::Hover] = c.contains("hoverProvider");
                caps[(int)Capability::Definition] = c.contains("definitionProvider");
                caps[(int)Capability::Declaration] = c.contains("declarationProvider");
                caps[(int)Capability::TypeDefinition] = c.contains("typeDefinitionProvider");
                caps[(int)Capability::Implementation] = c.contains("implementationProvider");
                caps[(int)Capability::References] = c.contains("referencesProvider");
                caps[(int)Capability::DocumentHighlight] = c.contains("documentHighlightProvider");
                caps[(int)Capability::DocumentSymbol] = c.contains("documentSymbolProvider");
                caps[(int)Capability::WorkspaceSymbol] = c.contains("workspaceSymbolProvider");
                caps[(int)Capability::CodeAction] = c.contains("codeActionProvider");
                caps[(int)Capability::CodeLens] = c.contains("codeLensProvider");
                caps[(int)Capability::Formatting] = c.contains("documentFormattingProvider");
                caps[(int)Capability::RangeFormatting] = c.contains("documentRangeFormattingProvider");
                caps[(int)Capability::Rename] = c.contains("renameProvider");
                caps[(int)Capability::PrepareRename] = c.contains("renameProvider") && c["renameProvider"].is_object() && c["renameProvider"].contains("prepareProvider");
                caps[(int)Capability::FoldingRange] = c.contains("foldingRangeProvider");
                caps[(int)Capability::SemanticTokens] = c.contains("semanticTokensProvider");
                caps[(int)Capability::InlayHint] = c.contains("inlayHintProvider");
                caps[(int)Capability::CallHierarchy] = c.contains("callHierarchyProvider");
                caps[(int)Capability::TypeHierarchy] = c.contains("typeHierarchyProvider");
            }
            notify("initialized", json::object());
            if (init_cb) init_cb(true);
        });
    }
    
    void stop() override {
        if (!running) return;
        request("shutdown", nullptr, [this](const json&) {
            notify("exit", nullptr);
        });
        running = false;
        if (reader.joinable()) reader.join();
        if (to_server) fclose(to_server);
        if (from_server) fclose(from_server);
        if (pid > 0) kill(pid, SIGTERM);
        to_server = from_server = nullptr;
    }
    
    bool is_running() const override { return running; }
    
    void open_document(const std::string& uri, const std::string& text) override {
        json params = {{"textDocument", {
            {"uri", uri}, {"languageId", lang_id}, {"version", ++doc_version}, {"text", text}
        }}};
        notify("textDocument/didOpen", params);
    }
    
    void change_document(const std::string& uri, const std::string& text, int version) override {
        json params = {
            {"textDocument", {{"uri", uri}, {"version", version > 0 ? version : ++doc_version}}},
            {"contentChanges", {{{"text", text}}}}
        };
        notify("textDocument/didChange", params);
    }
    
    void save_document(const std::string& uri) override {
        notify("textDocument/didSave", {{"textDocument", make_text_doc(uri)}});
    }
    
    void close_document(const std::string& uri) override {
        notify("textDocument/didClose", {{"textDocument", make_text_doc(uri)}});
    }
    
    void request_completion(const std::string& uri, Position pos, CompletionCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"position", make_position(pos)}};
        
        request("textDocument/completion", params, [cb](const json& result) {
            std::vector<CompletionItem> items;
            const json* arr = result.is_array() ? &result : 
                              (result.is_object() && result.contains("items")) ? &result["items"] : nullptr;
            if (arr) {
                for (const auto& item : *arr) {
                    CompletionItem ci;
                    ci.label = item["label"].get<std::string>();
                    if (item.contains("kind")) ci.kind = (CompletionItemKind)item["kind"].get<int>();
                    if (item.contains("detail")) ci.detail = item["detail"].get<std::string>();
                    ci.insertText = item.contains("insertText") ? item["insertText"].get<std::string>() : ci.label;
                    if (item.contains("documentation")) {
                        auto& doc = item["documentation"];
                        ci.documentation = doc.is_string() ? doc.get<std::string>() : 
                                          (doc.is_object() && doc.contains("value")) ? doc["value"].get<std::string>() : "";
                    }
                    items.push_back(ci);
                }
            }
            if (cb) cb(items);
        });
    }
    
    void request_hover(const std::string& uri, Position pos, HoverCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"position", make_position(pos)}};
        
        request("textDocument/hover", params, [cb](const json& result) {
            Hover h;
            if (!result.is_null() && result.contains("contents")) {
                auto& c = result["contents"];
                if (c.is_string()) h.contents = c.get<std::string>();
                else if (c.is_object() && c.contains("value")) h.contents = c["value"].get<std::string>();
                else if (c.is_array() && !c.empty()) {
                    auto& first = c[0];
                    h.contents = first.is_string() ? first.get<std::string>() : 
                                (first.is_object() && first.contains("value")) ? first["value"].get<std::string>() : "";
                }
            }
            if (cb) cb(h);
        });
    }
    
    void request_definition(const std::string& uri, Position pos, GotoCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"position", make_position(pos)}};
        
        request("textDocument/definition", params, [this, cb](const json& result) {
            std::vector<Location> locs;
            if (result.is_array()) for (const auto& v : result) locs.push_back(parse_location(v));
            else if (result.is_object() && result.contains("uri")) locs.push_back(parse_location(result));
            if (cb) cb(locs);
        });
    }
    
    void request_references(const std::string& uri, Position pos, GotoCallback cb) override {
        json params = {
            {"textDocument", make_text_doc(uri)},
            {"position", make_position(pos)},
            {"context", {{"includeDeclaration", true}}}
        };
        
        request("textDocument/references", params, [this, cb](const json& result) {
            std::vector<Location> locs;
            if (result.is_array()) for (const auto& v : result) locs.push_back(parse_location(v));
            if (cb) cb(locs);
        });
    }
    
    void request_signature_help(const std::string& uri, Position pos, SignatureHelpCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"position", make_position(pos)}};
        
        request("textDocument/signatureHelp", params, [cb](const json& result) {
            SignatureHelp sh;
            if (!result.is_null() && result.contains("signatures")) {
                for (const auto& sig : result["signatures"]) {
                    SignatureInfo si;
                    si.label = sig["label"].get<std::string>();
                    if (sig.contains("documentation")) {
                        auto& doc = sig["documentation"];
                        si.documentation = doc.is_string() ? doc.get<std::string>() : 
                                          (doc.is_object() && doc.contains("value")) ? doc["value"].get<std::string>() : "";
                    }
                    if (sig.contains("parameters")) {
                        for (const auto& p : sig["parameters"]) {
                            ParameterInfo pi;
                            if (p["label"].is_string()) pi.label = p["label"].get<std::string>();
                            if (p.contains("documentation")) {
                                auto& doc = p["documentation"];
                                pi.documentation = doc.is_string() ? doc.get<std::string>() : 
                                                  (doc.is_object() && doc.contains("value")) ? doc["value"].get<std::string>() : "";
                            }
                            si.parameters.push_back(pi);
                        }
                    }
                    sh.signatures.push_back(si);
                }
                if (result.contains("activeSignature")) sh.activeSignature = result["activeSignature"].get<int>();
                if (result.contains("activeParameter")) sh.activeParameter = result["activeParameter"].get<int>();
            }
            if (cb) cb(sh);
        });
    }
    
    void request_document_symbol(const std::string& uri, DocumentSymbolCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}};
        
        request("textDocument/documentSymbol", params, [this, cb](const json& result) {
            std::vector<DocumentSymbol> symbols;
            std::function<DocumentSymbol(const json&)> parse_symbol = [&](const json& s) -> DocumentSymbol {
                DocumentSymbol ds;
                ds.name = s["name"].get<std::string>();
                if (s.contains("detail")) ds.detail = s["detail"].get<std::string>();
                ds.kind = (SymbolKind)s["kind"].get<int>();
                ds.range = parse_range(s["range"]);
                ds.selectionRange = parse_range(s["selectionRange"]);
                if (s.contains("children")) {
                    for (const auto& c : s["children"]) ds.children.push_back(parse_symbol(c));
                }
                return ds;
            };
            if (result.is_array()) {
                for (const auto& s : result) {
                    if (s.contains("range")) symbols.push_back(parse_symbol(s));
                }
            }
            if (cb) cb(symbols);
        });
    }
    
    void request_workspace_symbol(const std::string& query, SymbolCallback cb) override {
        json params = {{"query", query}};
        
        request("workspace/symbol", params, [this, cb](const json& result) {
            std::vector<SymbolInformation> symbols;
            if (result.is_array()) {
                for (const auto& s : result) {
                    SymbolInformation si;
                    si.name = s["name"].get<std::string>();
                    si.kind = (SymbolKind)s["kind"].get<int>();
                    si.location = parse_location(s["location"]);
                    if (s.contains("containerName")) si.containerName = s["containerName"].get<std::string>();
                    symbols.push_back(si);
                }
            }
            if (cb) cb(symbols);
        });
    }
    
    void request_formatting(const std::string& uri, FormattingCallback cb) override {
        json params = {
            {"textDocument", make_text_doc(uri)},
            {"options", {{"tabSize", 4}, {"insertSpaces", true}}}
        };
        
        request("textDocument/formatting", params, [this, cb](const json& result) {
            std::vector<TextEdit> edits;
            if (result.is_array()) {
                for (const auto& e : result) {
                    edits.push_back({parse_range(e["range"]), e["newText"].get<std::string>()});
                }
            }
            if (cb) cb(edits);
        });
    }
    
    void request_range_formatting(const std::string& uri, Range range, FormattingCallback cb) override {
        json params = {
            {"textDocument", make_text_doc(uri)},
            {"range", make_range(range)},
            {"options", {{"tabSize", 4}, {"insertSpaces", true}}}
        };
        
        request("textDocument/rangeFormatting", params, [this, cb](const json& result) {
            std::vector<TextEdit> edits;
            if (result.is_array()) {
                for (const auto& e : result) {
                    edits.push_back({parse_range(e["range"]), e["newText"].get<std::string>()});
                }
            }
            if (cb) cb(edits);
        });
    }
    
    void request_rename(const std::string& uri, Position pos, const std::string& newName, RenameCallback cb) override {
        json params = {
            {"textDocument", make_text_doc(uri)},
            {"position", make_position(pos)},
            {"newName", newName}
        };
        
        request("textDocument/rename", params, [this, cb](const json& result) {
            WorkspaceEdit we;
            if (!result.is_null() && result.contains("changes")) {
                for (auto& [uri, edits] : result["changes"].items()) {
                    std::vector<TextEdit> te;
                    for (const auto& e : edits) {
                        te.push_back({parse_range(e["range"]), e["newText"].get<std::string>()});
                    }
                    we.changes.emplace_back(uri, te);
                }
            }
            if (cb) cb(we);
        });
    }
    
    void request_code_action(const std::string& uri, Range range, CodeActionCallback cb) override {
        json params = {
            {"textDocument", make_text_doc(uri)},
            {"range", make_range(range)},
            {"context", {{"diagnostics", json::array()}}}
        };
        
        request("textDocument/codeAction", params, [this, cb](const json& result) {
            std::vector<CodeAction> actions;
            if (result.is_array()) {
                for (const auto& a : result) {
                    CodeAction ca;
                    ca.title = a["title"].get<std::string>();
                    if (a.contains("kind")) ca.kind = a["kind"].get<std::string>();
                    if (a.contains("edit") && a["edit"].contains("changes")) {
                        for (auto& [uri, edits] : a["edit"]["changes"].items()) {
                            for (const auto& e : edits) {
                                ca.edits.push_back({parse_range(e["range"]), e["newText"].get<std::string>()});
                            }
                        }
                    }
                    actions.push_back(ca);
                }
            }
            if (cb) cb(actions);
        });
    }
    
    void request_document_highlight(const std::string& uri, Position pos, HighlightCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"position", make_position(pos)}};
        
        request("textDocument/documentHighlight", params, [this, cb](const json& result) {
            std::vector<DocumentHighlight> highlights;
            if (result.is_array()) {
                for (const auto& h : result) {
                    DocumentHighlight dh;
                    dh.range = parse_range(h["range"]);
                    if (h.contains("kind")) dh.kind = (DocumentHighlightKind)h["kind"].get<int>();
                    highlights.push_back(dh);
                }
            }
            if (cb) cb(highlights);
        });
    }
    
    void on_diagnostics(DiagnosticsCallback cb) override { diag_cb = std::move(cb); }
    void on_initialized(InitCallback cb) override { init_cb = std::move(cb); }
    void on_error(ErrorCallback cb) override { error_cb = std::move(cb); }
    
    bool has(Capability cap) const override {
        auto it = caps.find((int)cap);
        return it != caps.end() && it->second;
    }
    
    void request_declaration(const std::string& uri, Position pos, GotoCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"position", make_position(pos)}};
        request("textDocument/declaration", params, [this, cb](const json& result) {
            std::vector<Location> locs;
            if (result.is_array()) for (const auto& v : result) locs.push_back(parse_location(v));
            else if (result.is_object() && result.contains("uri")) locs.push_back(parse_location(result));
            if (cb) cb(locs);
        });
    }
    
    void request_type_definition(const std::string& uri, Position pos, GotoCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"position", make_position(pos)}};
        request("textDocument/typeDefinition", params, [this, cb](const json& result) {
            std::vector<Location> locs;
            if (result.is_array()) for (const auto& v : result) locs.push_back(parse_location(v));
            else if (result.is_object() && result.contains("uri")) locs.push_back(parse_location(result));
            if (cb) cb(locs);
        });
    }
    
    void request_implementation(const std::string& uri, Position pos, GotoCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"position", make_position(pos)}};
        request("textDocument/implementation", params, [this, cb](const json& result) {
            std::vector<Location> locs;
            if (result.is_array()) for (const auto& v : result) locs.push_back(parse_location(v));
            else if (result.is_object() && result.contains("uri")) locs.push_back(parse_location(result));
            if (cb) cb(locs);
        });
    }
    
    void request_semantic_tokens(const std::string& uri, SemanticTokensCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}};
        request("textDocument/semanticTokens/full", params, [cb](const json& result) {
            SemanticTokens st;
            if (!result.is_null()) {
                if (result.contains("resultId")) st.resultId = result["resultId"].get<std::string>();
                if (result.contains("data")) {
                    for (const auto& v : result["data"]) st.data.push_back(v.get<uint32_t>());
                }
            }
            if (cb) cb(st);
        });
    }
    
    void request_semantic_tokens_delta(const std::string& uri, const std::string& previousResultId, SemanticTokensDeltaCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"previousResultId", previousResultId}};
        request("textDocument/semanticTokens/full/delta", params, [cb](const json& result) {
            SemanticTokensDelta delta;
            if (!result.is_null()) {
                if (result.contains("resultId")) delta.resultId = result["resultId"].get<std::string>();
                if (result.contains("edits")) {
                    for (const auto& e : result["edits"]) {
                        SemanticTokensEdit edit;
                        edit.start = e["start"].get<uint32_t>();
                        edit.deleteCount = e["deleteCount"].get<uint32_t>();
                        if (e.contains("data")) {
                            for (const auto& v : e["data"]) edit.data.push_back(v.get<uint32_t>());
                        }
                        delta.edits.push_back(edit);
                    }
                }
            }
            if (cb) cb(delta);
        });
    }
    
    void request_inlay_hint(const std::string& uri, Range range, InlayHintCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"range", make_range(range)}};
        request("textDocument/inlayHint", params, [cb](const json& result) {
            std::vector<InlayHint> hints;
            if (result.is_array()) {
                for (const auto& h : result) {
                    InlayHint hint;
                    hint.position = {h["position"]["line"].get<int>(), h["position"]["character"].get<int>()};
                    if (h["label"].is_string()) hint.label = h["label"].get<std::string>();
                    if (h.contains("kind")) hint.kind = (InlayHintKind)h["kind"].get<int>();
                    hints.push_back(hint);
                }
            }
            if (cb) cb(hints);
        });
    }
    
    void request_code_lens(const std::string& uri, CodeLensCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}};
        request("textDocument/codeLens", params, [this, cb](const json& result) {
            std::vector<CodeLens> lenses;
            if (result.is_array()) {
                for (const auto& l : result) {
                    CodeLens lens;
                    lens.range = parse_range(l["range"]);
                    if (l.contains("command")) {
                        lens.title = l["command"]["title"].get<std::string>();
                        lens.command = l["command"]["command"].get<std::string>();
                    }
                    lenses.push_back(lens);
                }
            }
            if (cb) cb(lenses);
        });
    }
    
    void request_folding_range(const std::string& uri, FoldingRangeCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}};
        request("textDocument/foldingRange", params, [cb](const json& result) {
            std::vector<FoldingRange> ranges;
            if (result.is_array()) {
                for (const auto& r : result) {
                    FoldingRange fr;
                    fr.startLine = r["startLine"].get<int>();
                    fr.endLine = r["endLine"].get<int>();
                    ranges.push_back(fr);
                }
            }
            if (cb) cb(ranges);
        });
    }
    
    void request_call_hierarchy_prepare(const std::string& uri, Position pos, CallHierarchyPrepareCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"position", make_position(pos)}};
        request("textDocument/prepareCallHierarchy", params, [this, cb](const json& result) {
            std::vector<CallHierarchyItem> items;
            if (result.is_array()) {
                for (const auto& i : result) {
                    CallHierarchyItem item;
                    item.name = i["name"].get<std::string>();
                    item.kind = (SymbolKind)i["kind"].get<int>();
                    item.uri = i["uri"].get<std::string>();
                    item.range = parse_range(i["range"]);
                    item.selectionRange = parse_range(i["selectionRange"]);
                    items.push_back(item);
                }
            }
            if (cb) cb(items);
        });
    }
    
    void request_call_hierarchy_incoming(const CallHierarchyItem& item, CallHierarchyIncomingCallback cb) override {
        (void)item; (void)cb;
    }
    
    void request_call_hierarchy_outgoing(const CallHierarchyItem& item, CallHierarchyOutgoingCallback cb) override {
        (void)item; (void)cb;
    }
    
    void request_type_hierarchy_prepare(const std::string& uri, Position pos, TypeHierarchyPrepareCallback cb) override {
        (void)uri; (void)pos; (void)cb;
    }
    
    void request_type_hierarchy_supertypes(const TypeHierarchyItem& item, TypeHierarchyCallback cb) override {
        (void)item; (void)cb;
    }
    
    void request_type_hierarchy_subtypes(const TypeHierarchyItem& item, TypeHierarchyCallback cb) override {
        (void)item; (void)cb;
    }
    
    void request_prepare_rename(const std::string& uri, Position pos, PrepareRenameCallback cb) override {
        json params = {{"textDocument", make_text_doc(uri)}, {"position", make_position(pos)}};
        request("textDocument/prepareRename", params, [this, cb](const json& result) {
            Range range = {};
            std::string placeholder;
            if (!result.is_null() && result.contains("range")) {
                range = parse_range(result["range"]);
                if (result.contains("placeholder")) placeholder = result["placeholder"].get<std::string>();
            }
            if (cb) cb(range, placeholder);
        });
    }
    
    void cancel_request(int64_t id) override {
        notify("$/cancelRequest", {{"id", id}});
    }
    
    void execute_command(const std::string& command, const std::string& arguments) override {
        json args = arguments.empty() ? json::array() : json::parse(arguments, nullptr, false);
        notify("workspace/executeCommand", {{"command", command}, {"arguments", args.is_discarded() ? json::array() : args}});
    }
    
    void did_change_configuration(const std::string& settings) override {
        json s = settings.empty() ? json::object() : json::parse(settings, nullptr, false);
        notify("workspace/didChangeConfiguration", {{"settings", s.is_discarded() ? json::object() : s}});
    }
};

std::unique_ptr<Client> Client::create(const Options& opts) {
    return std::make_unique<ClientImpl>(opts);
}

}
