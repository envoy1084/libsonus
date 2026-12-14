# Discover processors

Run these commands after a Release preset build.

```sh
build/release/sonus catalog
build/release/sonus catalog describe sonus.oscillator.sine
build/release/sonus catalog --json
build/release/sonus catalog describe sonus.effect.gain --json
```

JSON uses schema_version 1 and a nodes array, even for one result. Nodes sort by ID. Ports and parameters retain declaration order. Each node has its own version starting at 1. Increase it when changing a control's meaning, default, domain, ordering or connection semantics. Keep stable IDs when changing display text. The CLI writes this fixed format directly with escaped strings and locale-independent numbers. It needs no JSON parser.

## C++ ownership

Include `<sonus/catalog/registry.hpp>`. Call `sonus::builtin_catalog()` on the control thread. It returns an independent registry with owned strings and vectors. Registry construction and registration can allocate. Registration returns an expected result with a field path and reason on invalid metadata. Failed registration leaves the registry unchanged. A successful insertion can invalidate pointers from find and spans from nodes. Finish registration before sharing read access.

```cpp
auto catalog = sonus::builtin_catalog();
const auto* sine = catalog.find("sonus.oscillator.sine");
if (!sine)
  return 1;
const std::array values{440.0, 0.1};
return sine->check_settings({48000, 2, 512}, values) == sonus::Status::ok ? 0 : 1;
```

Include `<array>` for this example. Only one version of each ID can be registered at once. Node IDs have dot-separated segments. A segment starts with a lowercase ASCII letter and continues with lowercase letters, digits or underscores. Port and parameter IDs use one segment and separate namespaces. Supply UTF-8 labels and descriptions.

## Connections

| Node ID | Input | Output | Parameters in order |
| --- | --- | --- | --- |
| sonus.oscillator.sine | None | out | frequency, amplitude |
| sonus.effect.gain | in | out | gain |

Both processors use the render format on every port. Each audio port supports one or two channels. Gain requires one input. The catalog can also describe control and event ports with zero audio channels. A single input accepts one connection. Sum allows multiple audio or control sources. Merge allows multiple event sources. These declarations describe connections for a future graph compiler. The current [processor host](processing.md) runs one processor per call.

See [parameter domains and mapping](parameters.md) before generating settings.
