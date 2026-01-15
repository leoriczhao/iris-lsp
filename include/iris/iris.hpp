// Iris - A lightweight C++ LSP client library
// https://github.com/your-repo/iris
//
// Usage:
//   #include <iris/iris.hpp>
//
//   auto client = iris::Client::create({
//       .server_command = "clangd",
//       .root_uri = "file:///path/to/project",
//       .language_id = "cpp"
//   });
//
//   client->on_diagnostics([](auto& uri, auto& diags) {
//       for (auto& d : diags) printf("%s\n", d.message.c_str());
//   });
//
//   client->open_document("file:///path/to/file.cpp", source_code);
//   client->request_completion(uri, {line, col}, [](auto& items) { ... });

#pragma once

#include "iris/types.hpp"
#include "iris/client.hpp"

#define IRIS_VERSION_MAJOR 0
#define IRIS_VERSION_MINOR 1
#define IRIS_VERSION_PATCH 0
#define IRIS_VERSION "0.1.0"
