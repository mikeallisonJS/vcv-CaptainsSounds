// DBugProtocol.hpp: the DBug expander protocol, version 1.
//
// DBug (Captain's Sounds) shows up to 20 lines of text sent by the module directly to its left. Any Rack 2 plugin can
// send to it: copy this file into your plugin verbatim and call it from your module's process():
//
//     void process(const ProcessArgs& args) override {
//         ...
//         if (++dbugCounter >= 256) {  // rate-limit: text is for people, not every sample
//             dbugCounter = 0;
//             if (dbug::Message* msg = dbug::beginMessage(this)) {
//                 dbug::printLine(msg, 0, "Cutoff: %.1f Hz", cutoff);
//                 dbug::printLine(msg, 1, "Input: %.3f V", in);
//                 dbug::sendMessage(this, msg, 2);
//             }
//         }
//     }
//
// beginMessage() returns nullptr unless the module on your right is DBug (found by plugin and model slug) with a
// buffer of this exact protocol version, so the call is safe next to any module and costs a few pointer checks and at
// most two short string compares when DBug is absent. Send at least twice a second: DBug clears its screen after one second
// without a message.
//
// How it works: Rack 2 expander messages. DBug allocates two Message buffers for its leftExpander and stamps their
// header. The sender writes text into DBug's leftExpander.producerMessage, never pointers, and requests a flip; Rack
// swaps the buffers at the end of the sample and DBug reads leftExpander.consumerMessage on the next one. DBug
// checks magic, version, size and line termination before it copies anything to its screen.
//
// This header depends only on the C++ standard library and on Rack's Module/Model/Plugin field names, so it never
// links against Captain's Sounds. Everything is in an inline versioned namespace, so plugins that carry different
// versions of this file never share a symbol.
//
// https://github.com/mikeallisonJS/vcv-CaptainsSounds/wiki/How-to-setup-your-plugins-to-use-DBug
//
// SPDX-License-Identifier: MIT
// This file alone is under the MIT License (the rest of Captain's Sounds is GPL-3.0), so plugins under any license can
// copy it:
//
// Copyright (c) 2020-2026 Mike Allison (Captain's Sounds)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
// documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
// rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
// Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
// WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
// OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
#pragma once
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace dbug {
    inline namespace v1 {
        // "DBug" as a little-endian uint32.
        constexpr uint32_t MAGIC = 0x67754244;
        constexpr uint32_t VERSION = 1;
        constexpr int MAX_LINES = 20;
        // Bytes per line, including the terminating NUL.
        constexpr int MAX_CHARS = 256;

        // The receiver: plugin->slug and model->slug of the DBug module.
        constexpr const char* PLUGIN_SLUG = "CaptainsSounds";
        constexpr const char* MODEL_SLUG = "DBug";

        struct Message {
            uint32_t magic;                    // MAGIC
            uint32_t version;                  // VERSION
            uint32_t size;                     // sizeof(Message)
            uint32_t fresh;                    // 1 when the sender wrote this message; DBug sets 0 once read
            uint32_t lineCount;                // 0..MAX_LINES
            char lines[MAX_LINES][MAX_CHARS];  // each of the first lineCount lines NUL-terminated
        };

        enum class Status {
            OK,
            NULL_BUFFER,
            BAD_MAGIC,
            BAD_VERSION,
            BAD_SIZE,
            TOO_MANY_LINES,
            UNTERMINATED_LINE,
        };

        inline const char* statusText(Status status) {
            switch (status) {
                case Status::OK:
                    return "ok";
                case Status::NULL_BUFFER:
                    return "no message buffer";
                case Status::BAD_MAGIC:
                    return "not a DBug message (bad magic)";
                case Status::BAD_VERSION:
                    return "unsupported DBug protocol version";
                case Status::BAD_SIZE:
                    return "message size does not match";
                case Status::TOO_MANY_LINES:
                    return "too many lines";
                case Status::UNTERMINATED_LINE:
                    return "line is not NUL-terminated";
            }
            return "unknown";
        }

        // Header fields only: is this buffer a Message of this protocol version?
        inline Status validateHeader(const Message* msg) {
            if (!msg)
                return Status::NULL_BUFFER;
            if (msg->magic != MAGIC)
                return Status::BAD_MAGIC;
            if (msg->version != VERSION)
                return Status::BAD_VERSION;
            if (msg->size != sizeof(Message))
                return Status::BAD_SIZE;
            return Status::OK;
        }

        // Receiver side: stamp an empty message. DBug calls this on both of its buffers.
        inline void init(Message* msg) {
            if (!msg)
                return;
            std::memset(msg, 0, sizeof(Message));
            msg->magic = MAGIC;
            msg->version = VERSION;
            msg->size = sizeof(Message);
        }

        // Copy text into line `line` (truncated to MAX_CHARS - 1 bytes, always NUL-terminated).
        inline void setLine(Message* msg, int line, const char* text) {
            if (!msg || line < 0 || line >= MAX_LINES)
                return;
            char* dst = msg->lines[line];
            if (!text)
                text = "";
            size_t n = 0;
            while (n < (size_t)MAX_CHARS - 1 && text[n] != '\0')
                n++;
            std::memcpy(dst, text, n);
            dst[n] = '\0';
        }

        // printf into line `line` (truncated, always NUL-terminated).
#if defined(__GNUC__) || defined(__clang__)
        __attribute__((format(printf, 3, 4)))
#endif
        inline void
        printLine(Message* msg, int line, const char* format, ...) {
            if (!msg || line < 0 || line >= MAX_LINES)
                return;
            va_list args;
            va_start(args, format);
            int n = std::vsnprintf(msg->lines[line], MAX_CHARS, format, args);
            va_end(args);
            if (n < 0)
                msg->lines[line][0] = '\0';
            msg->lines[line][MAX_CHARS - 1] = '\0';
        }

        // Fill a whole message from `count` C strings (nullptr entries become empty lines).
        inline Status encode(Message* msg, const char* const* lines, int count) {
            if (!msg)
                return Status::NULL_BUFFER;
            if (count < 0 || count > MAX_LINES)
                return Status::TOO_MANY_LINES;
            msg->magic = MAGIC;
            msg->version = VERSION;
            msg->size = sizeof(Message);
            for (int i = 0; i < count; i++)
                setLine(msg, i, lines ? lines[i] : nullptr);
            msg->lineCount = (uint32_t)count;
            msg->fresh = 1;
            return Status::OK;
        }

        // Is `buffer` a complete, well-formed message? Reads at most sizeof(Message) bytes, and only past the header
        // once the header says the buffer is that big.
        inline Status validate(const void* buffer) {
            const Message* msg = static_cast<const Message*>(buffer);
            Status status = validateHeader(msg);
            if (status != Status::OK)
                return status;
            if (msg->lineCount > (uint32_t)MAX_LINES)
                return Status::TOO_MANY_LINES;
            for (uint32_t i = 0; i < msg->lineCount; i++) {
                if (!std::memchr(msg->lines[i], '\0', MAX_CHARS))
                    return Status::UNTERMINATED_LINE;
            }
            return Status::OK;
        }

        // Validate, then copy the lines into `out` (lines past *lineCount are cleared). On any error `out` is cleared
        // and *lineCount is 0.
        inline Status decode(const void* buffer, char out[MAX_LINES][MAX_CHARS], int* lineCount) {
            Status status = validate(buffer);
            int count = 0;
            if (status == Status::OK) {
                const Message* msg = static_cast<const Message*>(buffer);
                count = (int)msg->lineCount;
                if (out) {
                    for (int i = 0; i < count; i++)
                        std::memcpy(out[i], msg->lines[i], MAX_CHARS);
                }
            }
            if (out) {
                for (int i = count; i < MAX_LINES; i++)
                    out[i][0] = '\0';
            }
            if (lineCount)
                *lineCount = count;
            return status;
        }

        // ---- Rack glue. TModule is rack::Module (a template only so this file needs no Rack include). ----

        // Is `module` a DBug? Compares slugs, never pointers or types, so it works across plugins.
        template <typename TModule>
        bool isDBug(const TModule* module) {
            return module && module->model && module->model->plugin && module->model->plugin->slug == PLUGIN_SLUG &&
                   module->model->slug == MODEL_SLUG;
        }

        // Sender: if DBug is directly to the right of `self` and speaks this version, return its producer buffer to
        // write into (then call sendMessage), otherwise nullptr.
        template <typename TModule>
        Message* beginMessage(TModule* self) {
            if (!self)
                return nullptr;
            auto* right = self->rightExpander.module;
            if (!isDBug(right))
                return nullptr;
            Message* msg = static_cast<Message*>(right->leftExpander.producerMessage);
            if (validateHeader(msg) != Status::OK)
                return nullptr;
            msg->fresh = 0;
            return msg;
        }

        // Sender: finish a message from beginMessage() with `lineCount` lines and ask Rack to deliver it.
        template <typename TModule>
        void sendMessage(TModule* self, Message* msg, int lineCount) {
            if (!self || !msg || !self->rightExpander.module)
                return;
            if (lineCount < 0)
                lineCount = 0;
            if (lineCount > MAX_LINES)
                lineCount = MAX_LINES;
            for (int i = 0; i < lineCount; i++)
                msg->lines[i][MAX_CHARS - 1] = '\0';
            msg->lineCount = (uint32_t)lineCount;
            msg->fresh = 1;
            self->rightExpander.module->leftExpander.messageFlipRequested = true;
        }
    }  // namespace v1
}  // namespace dbug
