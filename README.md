# Iris

A C++17 LSP (Language Server Protocol) client library for Linux.

## Features

- Document Synchronization: `didOpen`, `didChange`, `didSave`, `didClose`
- Navigation: Go to Definition, Find References, Document Highlights
- IntelliSense: Code Completion, Hover, Signature Help
- Symbols: Document Symbols, Workspace Symbols
- Refactoring: Rename, Code Actions, Formatting
- Diagnostics: Real-time notifications via callbacks

## Build

```bash
mkdir build && cd build
cmake ..
make
```

Produces `libiris.a` (static) and `libiris.so` (shared).

## Usage

Link against iris and include headers:

```cmake
add_subdirectory(iris)
target_link_libraries(your_app iris)
```

```cpp
#include <iris/iris.hpp>

int main() {
    auto client = iris::Client::create({
        .server_command = "clangd",
        .root_uri = "file:///path/to/project",
        .language_id = "cpp"
    });

    client->on_diagnostics([](const std::string& uri, const auto& diags) {
        for (const auto& d : diags)
            printf("%s:%d: %s\n", uri.c_str(), d.range.start.line, d.message.c_str());
    });

    client->on_initialized([&](bool ok) {
        if (!ok) return;
        client->open_document("file:///path/main.cpp", "int main() {}");
        client->request_hover("file:///path/main.cpp", {0, 4}, [](const auto& h) {
            printf("Hover: %s\n", h.contents.c_str());
        });
    });

    getchar();
}
```

## API

See [include/iris/client.hpp](include/iris/client.hpp) for the full interface.

## Requirements

- C++17
- Linux (POSIX fork/pipe)
- nlohmann/json (bundled)

## License

MIT
