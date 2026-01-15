#include <iris/iris.hpp>
#include <iostream>
#include <fstream>
#include <sstream>

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: " << argv[0] << " <file.cpp>\n";
        return 1;
    }
    
    std::string filename = argv[1];
    std::ifstream file(filename);
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();
    
    auto* server = iris::find_server(filename);
    if (!server) {
        std::cerr << "No LSP server for: " << filename << "\n";
        return 1;
    }
    
    std::string uri = "file://" + filename;
    std::string root = filename.substr(0, filename.rfind('/'));
    
    auto client = iris::Client::create({
        .server_command = server->command,
        .root_uri = "file://" + root,
        .language_id = server->language_id
    });
    
    client->on_diagnostics([](const std::string& uri, const std::vector<iris::Diagnostic>& diags) {
        std::cout << "Diagnostics for " << uri << ":\n";
        for (const auto& d : diags) {
            const char* sev = d.severity == iris::DiagnosticSeverity::Error ? "ERROR" :
                              d.severity == iris::DiagnosticSeverity::Warning ? "WARN" : "INFO";
            std::cout << "  [" << sev << "] " << d.range.start.line + 1 << ":" 
                      << d.range.start.character << " " << d.message << "\n";
        }
    });
    
    client->on_initialized([&](bool success) {
        if (!success) {
            std::cerr << "Failed to initialize LSP\n";
            return;
        }
        std::cout << "LSP initialized\n";
        client->open_document(uri, content);
    });
    
    std::cout << "Press Enter to request completion at line 5, col 0...\n";
    std::cin.get();
    
    client->request_completion(uri, {4, 0}, [](const std::vector<iris::CompletionItem>& items) {
        std::cout << "Completions:\n";
        for (const auto& item : items) {
            std::cout << "  " << item.label << "\n";
        }
    });
    
    std::cout << "Press Enter to exit...\n";
    std::cin.get();
    
    return 0;
}
