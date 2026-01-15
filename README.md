# Iris

Iris is a header-only C++17 LSP (Language Server Protocol) client library for Linux. It provides a simple, asynchronous interface to communicate with language servers using standard pipes.

## Features

Iris supports the following LSP methods and features:

- **Document Synchronization**: `didOpen`, `didChange`, `didSave`, `didClose`
- **Navigation**: Go to Definition, Find References, Document Highlights
- **IntelliSense**: Code Completion, Hover Information, Signature Help
- **Symbols**: Document Symbols, Workspace Symbols
- **Refactoring**: Rename, Code Actions, Formatting (Full and Range)
- **Diagnostics**: Real-time diagnostic notifications via callbacks
- **Process Management**: Automatic server lifecycle management via `fork`/`pipe`

## Installation

Iris is a header-only library. To install, simply copy the `include/iris` directory into your project's include path. 

*Note: The implementation is contained in `src/client.cpp`. You should also include this file in your project's build.*

## Quick Start

```cpp
#include <iris/iris.hpp>
#include <iostream>

int main() {
    // 1. Create the client
    auto client = iris::Client::create({
        .server_command = "clangd",
        .root_uri = "file:///path/to/project",
        .language_id = "cpp"
    });

    // 2. Set up diagnostic handling
    client->on_diagnostics([](const std::string& uri, const auto& diags) {
        for (const auto& d : diags) {
            std::cout << uri << ":" << d.range.start.line << " - " << d.message << std::endl;
        }
    });

    // 3. Initialize and use the client
    client->on_initialized([&](bool success) {
        if (success) {
            client->open_document("file:///path/to/project/main.cpp", "int main() {}");
            
            // Request hover information
            client->request_hover("file:///path/to/project/main.cpp", {0, 4}, [](const auto& hover) {
                std::cout << "Hover contents: " << hover.contents << std::endl;
            });
        }
    });

    // Keep the program running to receive callbacks
    std::cin.get();
    return 0;
}
```

## API Reference

The core API is defined in the following headers:

- [include/iris/client.hpp](include/iris/client.hpp) - The `iris::Client` interface and options.
- [include/iris/types.hpp](include/iris/types.hpp) - LSP structures (Position, Range, Diagnostic, etc.).

## Requirements

- **Language**: C++17 or later
- **Platform**: Linux (uses POSIX `fork`, `pipe`, and `dup2`)
- **Dependencies**: `nlohmann/json` (bundled in `include/iris/json.hpp`)

## License

MIT
