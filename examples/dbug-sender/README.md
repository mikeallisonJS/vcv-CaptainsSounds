# DBug sender example

A complete, minimal Rack 2 plugin (`DBugExample`, one module `HelloDBug`) that sends five lines of text to
[Captain's Sounds DBug](../../README.md#utils). Use it as the template for adding DBug output to your own modules.

## Use DBug from your plugin

1. Copy [`src/DBugProtocol.hpp`](src/DBugProtocol.hpp) into your plugin's `src/`, unchanged. It needs only the
   C++ standard library and `rack.hpp`, and links against nothing from Captain's Sounds. It is MIT-licensed (the
   rest of Captain's Sounds is GPL-3.0), so your plugin can use any license.
2. In your module's `process()`, every few hundred samples:

   ```cpp
   #include "DBugProtocol.hpp"

   // in your Module:
   dsp::ClockDivider dbugDivider;  // dbugDivider.setDivision(256) in the constructor

   void process(const ProcessArgs& args) override {
       // ... your DSP ...
       if (dbugDivider.process()) {
           if (dbug::Message* msg = dbug::beginMessage(this)) {
               dbug::printLine(msg, 0, "Cutoff: %.1f Hz", cutoff);
               dbug::printLine(msg, 1, "Input: %.3f V", in);
               dbug::sendMessage(this, msg, 2);
           }
       }
   }
   ```

3. In Rack, put DBug directly to the right of your module.

`beginMessage()` returns `nullptr` unless the module on your right is DBug, so the code is safe next to any module.
`printLine()` is `printf` into one line; `setLine()` copies a plain string. Up to 20 lines of 255 characters are sent;
longer lines are cut. DBug clears its screen after a second without a message, so send at least twice a second.

## The protocol (version 1)

- **Transport:** Rack 2 expander messages. DBug allocates two `dbug::Message` buffers for its `leftExpander` and
  stamps their header. The sender writes into `rightExpander.module->leftExpander.producerMessage` and sets
  `messageFlipRequested`; Rack swaps the buffers at the end of the sample and DBug reads `consumerMessage`.
- **Finding DBug:** `model->plugin->slug == "CaptainsSounds"` and `model->slug == "DBug"`. Never compare `Model*`
  pointers or `dynamic_cast`: each plugin is its own shared library.
- **Message:** a plain struct, `magic` (`0x67754244`, "DBug"), `version` (1), `size` (`sizeof(dbug::Message)`),
  `fresh`, `lineCount`, then `char lines[20][256]`. Text only, never pointers, and every line NUL-terminated.
- **Checks:** the sender writes only into a buffer whose header matches its own version. DBug rejects a message with
  the wrong magic, version or size, more than 20 lines, or a line without a NUL, and shows why.
- **Versioning:** a new layout gets a new `VERSION` and a new inline namespace (`dbug::v2`), so plugins carrying
  different copies of the header never clash.

## Build this example

```sh
export RACK_DIR=/path/to/Rack-SDK
make -C examples/dbug-sender install   # or dist
```
