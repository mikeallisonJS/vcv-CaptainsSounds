// Unit tests for the DBug protocol (src/DBugProtocol.hpp) and DBug's receiver (src/DBugReceiver.hpp).
// Neither needs Rack: the protocol's Rack glue is templated on the module type, so the fakes below stand in for
// rack::Module / Model / Plugin with the same field names. Run with `make -C tests`.
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include "DBugProtocol.hpp"
#include "DBugReceiver.hpp"

using captainssounds::DBugReceiver;
using captainssounds::DBugScreen;
using dbug::Message;
using dbug::Status;

static int failures = 0;
static int checks = 0;

#define CHECK(cond)                                                                \
    do {                                                                           \
        checks++;                                                                  \
        if (!(cond)) {                                                             \
            failures++;                                                            \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
        }                                                                          \
    } while (0)

// ---- Fakes with rack's field names ----
struct FakePlugin {
    std::string slug;
};
struct FakeModel {
    FakePlugin* plugin;
    std::string slug;
};
struct FakeModule {
    struct Expander {
        FakeModule* module = nullptr;
        void* producerMessage = nullptr;
        void* consumerMessage = nullptr;
        bool messageFlipRequested = false;
    };
    FakeModel* model = nullptr;
    Expander leftExpander;
    Expander rightExpander;
};

static FakePlugin csPlugin{"CaptainsSounds"};
static FakePlugin otherPlugin{"SomeoneElse"};
static FakeModel dbugModel{&csPlugin, "DBug"};
static FakeModel dipModel{&csPlugin, "Dip"};
static FakeModel otherDbugModel{&otherPlugin, "DBug"};  // same model slug, different plugin
static FakeModel audioModel{&otherPlugin, "AudioInterface"};

// A DBug made the way the real one is: it owns two stamped buffers.
struct FakeDBug {
    FakeModule module;
    std::unique_ptr<Message> a{new Message}, b{new Message};
    DBugReceiver receiver;
    FakeDBug() {
        module.model = &dbugModel;
        module.leftExpander.producerMessage = a.get();
        module.leftExpander.consumerMessage = b.get();
        receiver.reset(a.get(), b.get(), false);
    }
    Message* producer() { return static_cast<Message*>(module.leftExpander.producerMessage); }
    Message* consumer() { return static_cast<Message*>(module.leftExpander.consumerMessage); }
    // What Rack does at the end of each sample.
    void flip() {
        if (module.leftExpander.messageFlipRequested) {
            std::swap(module.leftExpander.producerMessage, module.leftExpander.consumerMessage);
            module.leftExpander.messageFlipRequested = false;
        }
    }
    // One "sample" of `elapsed` seconds; the screen clears after `quiet` seconds without a message.
    void process(double quiet = 100.0, double elapsed = 1.0) {
        receiver.process(consumer(), module.leftExpander.module != nullptr, elapsed, quiet);
    }
};

static void placeLeftOf(FakeModule& left, FakeDBug& dbug) {
    left.rightExpander.module = &dbug.module;
    dbug.module.leftExpander.module = &left;
    dbug.receiver.reset(dbug.producer(), dbug.consumer(), true);  // Rack's onExpanderChange
}

// ---- encode / validate / decode ----

static void testEncodeDecodeRoundTrip() {
    Message msg;
    dbug::init(&msg);
    const char* lines[] = {"hello", nullptr, "third"};
    CHECK(dbug::encode(&msg, lines, 3) == Status::OK);
    CHECK(msg.fresh == 1);
    CHECK(msg.lineCount == 3);
    CHECK(dbug::validate(&msg) == Status::OK);

    char out[dbug::MAX_LINES][dbug::MAX_CHARS];
    std::memset(out, 'x', sizeof(out));
    int count = -1;
    CHECK(dbug::decode(&msg, out, &count) == Status::OK);
    CHECK(count == 3);
    CHECK(std::strcmp(out[0], "hello") == 0);
    CHECK(std::strcmp(out[1], "") == 0);
    CHECK(std::strcmp(out[2], "third") == 0);
    CHECK(out[3][0] == '\0' && out[19][0] == '\0');  // lines past count cleared
}

static void testEncodeTruncatesLongLines() {
    Message msg;
    dbug::init(&msg);
    std::string longLine(1000, 'a');
    const char* lines[] = {longLine.c_str()};
    CHECK(dbug::encode(&msg, lines, 1) == Status::OK);
    CHECK(std::strlen(msg.lines[0]) == (size_t)dbug::MAX_CHARS - 1);
    CHECK(dbug::validate(&msg) == Status::OK);

    dbug::printLine(&msg, 1, "%s %d", longLine.c_str(), 42);
    CHECK(std::strlen(msg.lines[1]) == (size_t)dbug::MAX_CHARS - 1);
    dbug::printLine(&msg, 2, "v=%.2f", 1.5);
    CHECK(std::strcmp(msg.lines[2], "v=1.50") == 0);
}

static void testEncodeRejectsBadArguments() {
    Message msg;
    dbug::init(&msg);
    const char* lines[21] = {};
    CHECK(dbug::encode(nullptr, lines, 1) == Status::NULL_BUFFER);
    CHECK(dbug::encode(&msg, lines, 21) == Status::TOO_MANY_LINES);
    CHECK(dbug::encode(&msg, lines, -1) == Status::TOO_MANY_LINES);
    // out-of-range lines are ignored, not written
    dbug::setLine(&msg, -1, "x");
    dbug::setLine(&msg, dbug::MAX_LINES, "x");
    dbug::printLine(&msg, dbug::MAX_LINES, "x");
    dbug::setLine(nullptr, 0, "x");
    CHECK(dbug::encode(&msg, lines, 20) == Status::OK);
}

static void testNullBuffers() {
    CHECK(dbug::validate(nullptr) == Status::NULL_BUFFER);
    CHECK(dbug::validateHeader(nullptr) == Status::NULL_BUFFER);
    char out[dbug::MAX_LINES][dbug::MAX_CHARS];
    out[0][0] = 'x';
    int count = 7;
    CHECK(dbug::decode(nullptr, out, &count) == Status::NULL_BUFFER);
    CHECK(count == 0);
    CHECK(out[0][0] == '\0');
    // null out / count pointers are allowed
    Message msg;
    dbug::init(&msg);
    CHECK(dbug::decode(&msg, nullptr, nullptr) == Status::OK);
    dbug::init(nullptr);  // no crash
}

static void testBadMagic() {
    Message msg;
    const char* lines[] = {"x"};
    dbug::encode(&msg, lines, 1);
    msg.magic = 0xdeadbeef;
    CHECK(dbug::validate(&msg) == Status::BAD_MAGIC);
    char out[dbug::MAX_LINES][dbug::MAX_CHARS];
    int count = 9;
    CHECK(dbug::decode(&msg, out, &count) == Status::BAD_MAGIC);
    CHECK(count == 0 && out[0][0] == '\0');

    // A Message full of junk bytes (e.g. a neighbour that scribbled over it) is not valid.
    Message junk;
    unsigned char* bytes = reinterpret_cast<unsigned char*>(&junk);
    for (size_t i = 0; i < sizeof(junk); i++)
        bytes[i] = (unsigned char)(i * 37 + 11);
    CHECK(dbug::validate(&junk) != Status::OK);
}

static void testWrongVersionAndSize() {
    Message msg;
    const char* lines[] = {"x"};
    dbug::encode(&msg, lines, 1);
    msg.version = dbug::VERSION + 1;
    CHECK(dbug::validate(&msg) == Status::BAD_VERSION);
    msg.version = 0;
    CHECK(dbug::validate(&msg) == Status::BAD_VERSION);
    msg.version = dbug::VERSION;
    msg.size = sizeof(Message) + 4;
    CHECK(dbug::validate(&msg) == Status::BAD_SIZE);
    msg.size = sizeof(Message);
    msg.lineCount = dbug::MAX_LINES + 1;
    CHECK(dbug::validate(&msg) == Status::TOO_MANY_LINES);
    msg.lineCount = 0xffffffffu;
    CHECK(dbug::validate(&msg) == Status::TOO_MANY_LINES);
}

static void testUnterminatedLine() {
    Message msg;
    const char* lines[] = {"ok", "ok"};
    dbug::encode(&msg, lines, 2);
    std::memset(msg.lines[1], 'A', dbug::MAX_CHARS);  // no NUL anywhere in the line
    CHECK(dbug::validate(&msg) == Status::UNTERMINATED_LINE);
    char out[dbug::MAX_LINES][dbug::MAX_CHARS];
    int count = 0;
    CHECK(dbug::decode(&msg, out, &count) == Status::UNTERMINATED_LINE);
    CHECK(count == 0);
    // An unterminated line beyond lineCount is not read.
    msg.lineCount = 1;
    CHECK(dbug::validate(&msg) == Status::OK);
    // sendMessage terminates lines a careless sender left open.
    FakeModule sender;
    FakeDBug d;
    placeLeftOf(sender, d);
    Message* p = dbug::beginMessage(&sender);
    CHECK(p != nullptr);
    if (p) {
        std::memset(p->lines[0], 'B', dbug::MAX_CHARS);
        dbug::sendMessage(&sender, p, 1);
        CHECK(dbug::validate(p) == Status::OK);
    }
}

// ---- sender glue ----

static void testIsDBugBySlug() {
    FakeModule m;
    CHECK(!dbug::isDBug<FakeModule>(nullptr));
    CHECK(!dbug::isDBug(&m));  // no model
    m.model = &dipModel;
    CHECK(!dbug::isDBug(&m));
    m.model = &otherDbugModel;
    CHECK(!dbug::isDBug(&m));
    FakeModel noPlugin{nullptr, "DBug"};
    m.model = &noPlugin;
    CHECK(!dbug::isDBug(&m));
    m.model = &dbugModel;
    CHECK(dbug::isDBug(&m));
    // A copy of the model (as another plugin would have) still matches: slugs, not pointers.
    FakePlugin copyPlugin{"CaptainsSounds"};
    FakeModel copyModel{&copyPlugin, "DBug"};
    m.model = &copyModel;
    CHECK(dbug::isDBug(&m));
}

static void testBeginMessageOnlyForDBug() {
    FakeModule sender;
    CHECK(dbug::beginMessage(&sender) == nullptr);  // nothing on the right
    CHECK(dbug::beginMessage<FakeModule>(nullptr) == nullptr);

    // A non-DBug neighbour: never touched, even if it has buffers.
    FakeModule audio;
    audio.model = &audioModel;
    Message theirs;
    std::memset(&theirs, 0x5a, sizeof(theirs));
    audio.leftExpander.producerMessage = &theirs;
    sender.rightExpander.module = &audio;
    CHECK(dbug::beginMessage(&sender) == nullptr);
    dbug::sendMessage(&sender, nullptr, 3);
    CHECK(!audio.leftExpander.messageFlipRequested);
    unsigned char expect[sizeof(Message)];
    std::memset(expect, 0x5a, sizeof(expect));
    CHECK(std::memcmp(&theirs, expect, sizeof(theirs)) == 0);

    // A DBug without buffers, or with a buffer of another version: no message.
    FakeModule bare;
    bare.model = &dbugModel;
    sender.rightExpander.module = &bare;
    CHECK(dbug::beginMessage(&sender) == nullptr);
    Message future;
    dbug::init(&future);
    future.version = dbug::VERSION + 1;
    bare.leftExpander.producerMessage = &future;
    CHECK(dbug::beginMessage(&sender) == nullptr);
}

// ---- receiver ----

static void sendLines(FakeModule& sender, FakeDBug& d, const char* first, int count) {
    Message* msg = dbug::beginMessage(&sender);
    CHECK(msg != nullptr);
    if (!msg)
        return;
    for (int i = 0; i < count; i++)
        dbug::printLine(msg, i, "%s %d", first, i);
    dbug::sendMessage(&sender, msg, count);
    CHECK(d.module.leftExpander.messageFlipRequested);
}

static void testReceiverEndToEnd() {
    FakeDBug d;
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::NO_NEIGHBOUR);

    FakeModule dip;
    dip.model = &dipModel;
    placeLeftOf(dip, d);
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::WAITING);

    sendLines(dip, d, "line", 6);
    d.flip();
    d.receiver.dirty = false;
    d.process();
    CHECK(d.receiver.dirty);
    CHECK(d.receiver.screen.state == DBugScreen::SHOWING);
    CHECK(d.receiver.screen.lineCount == 6);
    CHECK(std::strcmp(d.receiver.screen.lines[5], "line 5") == 0);
    // The consumed buffer is marked read and still stamped, ready to come back as the producer.
    CHECK(d.consumer()->fresh == 0);
    CHECK(dbug::validateHeader(d.consumer()) == Status::OK);

    // Next samples: nothing new, screen kept until it goes quiet.
    for (int i = 0; i < 100; i++)
        d.process(100.0);
    CHECK(d.receiver.screen.state == DBugScreen::SHOWING);
    // Fewer lines next time: the stale ones disappear.
    sendLines(dip, d, "again", 2);
    d.flip();
    d.process(100.0);
    CHECK(d.receiver.screen.lineCount == 2);
    CHECK(d.receiver.screen.lines[2][0] == '\0');

    // Quiet: after `quiet` samples without a message, back to waiting.
    for (int i = 0; i < 101; i++)
        d.process(100.0);
    CHECK(d.receiver.screen.state == DBugScreen::WAITING);
    CHECK(d.receiver.screen.lineCount == 0);

    // Both buffers keep working after many flips.
    for (int round = 0; round < 10; round++) {
        sendLines(dip, d, "round", round + 1);
        d.flip();
        d.process();
        CHECK(d.receiver.screen.state == DBugScreen::SHOWING);
        CHECK(d.receiver.screen.lineCount == round + 1);
    }
}

static void testReceiverRejectsBadMessages() {
    FakeDBug d;
    FakeModule dip;
    dip.model = &dipModel;
    placeLeftOf(dip, d);

    Message* msg = dbug::beginMessage(&dip);
    CHECK(msg != nullptr);
    if (!msg)
        return;
    dbug::setLine(msg, 0, "x");
    dbug::sendMessage(&dip, msg, 1);
    msg->version = 99;  // a sender that ignored the header check
    d.flip();
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::REJECTED);
    CHECK(d.receiver.screen.rejected == Status::BAD_VERSION);
    CHECK(d.receiver.screen.lineCount == 0);
    // Header repaired, so the next good message gets through.
    CHECK(dbug::validateHeader(d.consumer()) == Status::OK);
    sendLines(dip, d, "good", 1);
    d.flip();
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::SHOWING);

    // Garbage in our consumer buffer.
    std::memset(d.consumer(), 0xff, sizeof(Message));
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::REJECTED);
    CHECK(d.receiver.screen.rejected == Status::BAD_MAGIC);
    CHECK(dbug::validateHeader(d.consumer()) == Status::OK);

    // A null consumer is ignored.
    d.receiver.process(nullptr, true, 1.0, 100.0);
}

static void testReceiverNeighbourChange() {
    FakeDBug d;
    FakeModule dip;
    dip.model = &dipModel;
    placeLeftOf(dip, d);
    sendLines(dip, d, "dip", 3);
    d.flip();
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::SHOWING);

    // Dip writes a message and is replaced before DBug reads it.
    sendLines(dip, d, "stale", 3);
    d.flip();
    FakeModule audio;
    audio.model = &audioModel;
    dip.rightExpander.module = nullptr;
    placeLeftOf(audio, d);
    CHECK(d.receiver.screen.state == DBugScreen::WAITING);
    CHECK(d.receiver.screen.lineCount == 0);
    d.process();
    // The stale message from the old neighbour is gone.
    CHECK(d.receiver.screen.state == DBugScreen::WAITING);
    for (int i = 0; i < 1000; i++)
        d.process();
    CHECK(d.receiver.screen.state == DBugScreen::WAITING);

    // Neighbour removed.
    d.module.leftExpander.module = nullptr;
    d.receiver.reset(d.producer(), d.consumer(), false);
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::NO_NEIGHBOUR);
    // Even without the expander event, losing the neighbour clears the screen.
    placeLeftOf(dip, d);
    sendLines(dip, d, "dip", 2);
    d.flip();
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::SHOWING);
    d.module.leftExpander.module = nullptr;
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::NO_NEIGHBOUR);
    CHECK(d.receiver.screen.lineCount == 0);
}

static void testQuietIsMeasuredInTime() {
    // 0.5 s quiet at 48 kHz, then the sample rate changes to 96 kHz: the screen still clears after 1 s in total.
    FakeDBug d;
    FakeModule dip;
    dip.model = &dipModel;
    placeLeftOf(dip, d);
    sendLines(dip, d, "dip", 1);
    d.flip();
    d.process(1.0, 1.0 / 48000);
    CHECK(d.receiver.screen.state == DBugScreen::SHOWING);
    for (int i = 0; i < 24000; i++)
        d.process(1.0, 1.0 / 48000);
    CHECK(d.receiver.screen.state == DBugScreen::SHOWING);
    for (int i = 0; i < 47990; i++)
        d.process(1.0, 1.0 / 96000);
    CHECK(d.receiver.screen.state == DBugScreen::SHOWING);
    for (int i = 0; i < 20; i++)
        d.process(1.0, 1.0 / 96000);
    CHECK(d.receiver.screen.state == DBugScreen::WAITING);
}

static void testBypass() {
    FakeDBug d;
    FakeModule dip;
    dip.model = &dipModel;
    placeLeftOf(dip, d);
    sendLines(dip, d, "dip", 3);
    d.flip();
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::SHOWING);

    // Bypassed: the text goes away at once, and whatever Dip keeps sending is dropped.
    d.receiver.dirty = false;
    d.receiver.bypass(d.consumer());
    CHECK(d.receiver.dirty);
    CHECK(d.receiver.screen.state == DBugScreen::BYPASSED);
    CHECK(d.receiver.screen.lineCount == 0);
    sendLines(dip, d, "while bypassed", 2);
    d.flip();
    d.receiver.bypass(d.consumer());
    CHECK(d.consumer()->fresh == 0);
    CHECK(dbug::validateHeader(d.consumer()) == Status::OK);

    // Neighbour replaced while bypassed, then resumed: no old text, just waiting.
    FakeModule audio;
    audio.model = &audioModel;
    dip.rightExpander.module = nullptr;
    placeLeftOf(audio, d);
    d.receiver.bypass(d.consumer());
    CHECK(d.receiver.screen.state == DBugScreen::BYPASSED);
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::WAITING);
    CHECK(d.receiver.screen.lineCount == 0);

    // Resumed next to a sender: its new messages show again.
    placeLeftOf(dip, d);
    sendLines(dip, d, "after", 1);
    d.flip();
    d.process();
    CHECK(d.receiver.screen.state == DBugScreen::SHOWING);
    CHECK(std::strcmp(d.receiver.screen.lines[0], "after 0") == 0);
    d.receiver.bypass(nullptr);  // no crash
}

static void testDBugNextToDBug() {
    // DBug never sends, so a DBug on the left just leaves us waiting.
    FakeDBug left, right;
    placeLeftOf(left.module, right);
    CHECK(dbug::beginMessage(&left.module) != nullptr);  // it could, but DBug never does
    for (int i = 0; i < 10; i++) {
        right.process();
        right.flip();
    }
    CHECK(right.receiver.screen.state == DBugScreen::WAITING);
}

int main() {
    testEncodeDecodeRoundTrip();
    testEncodeTruncatesLongLines();
    testEncodeRejectsBadArguments();
    testNullBuffers();
    testBadMagic();
    testWrongVersionAndSize();
    testUnterminatedLine();
    testIsDBugBySlug();
    testBeginMessageOnlyForDBug();
    testReceiverEndToEnd();
    testReceiverRejectsBadMessages();
    testReceiverNeighbourChange();
    testQuietIsMeasuredInTime();
    testBypass();
    testDBugNextToDBug();
    if (failures) {
        std::fprintf(stderr, "%d of %d checks failed\n", failures, checks);
        return 1;
    }
    std::printf("all %d checks passed\n", checks);
    return 0;
}
