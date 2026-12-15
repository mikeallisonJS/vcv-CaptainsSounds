#pragma once
#include <cstring>
#include "DBugProtocol.hpp"

namespace captainssounds {
    // What the DBug screen shows. Owned by DBug, never points into another module.
    struct DBugScreen {
        enum State {
            NO_NEIGHBOUR,  // nothing to the left
            WAITING,       // a module to the left, but no (recent) message from it
            SHOWING,       // lines hold the last valid message
            REJECTED,      // the last message failed validation; `rejected` says why
        };
        State state = NO_NEIGHBOUR;
        dbug::Status rejected = dbug::Status::OK;
        int lineCount = 0;
        char lines[dbug::MAX_LINES][dbug::MAX_CHARS] = {};

        void clear(State newState) {
            state = newState;
            rejected = dbug::Status::OK;
            lineCount = 0;
            for (int i = 0; i < dbug::MAX_LINES; i++)
                lines[i][0] = '\0';
        }
    };

    // DBug's engine-side logic, free of Rack so it can be unit-tested. Runs on the engine thread only.
    struct DBugReceiver {
        DBugScreen screen;
        // Set whenever `screen` changes; the module clears it once it has published the screen to the UI.
        bool dirty = true;
        // Samples since the last valid message.
        long samplesSinceMessage = 0;

        // Neighbour changed (or went away): forget everything it sent, including anything still in our buffers.
        void reset(dbug::Message* producer, dbug::Message* consumer, bool hasNeighbour) {
            dbug::init(producer);
            dbug::init(consumer);
            screen.clear(hasNeighbour ? DBugScreen::WAITING : DBugScreen::NO_NEIGHBOUR);
            samplesSinceMessage = 0;
            dirty = true;
        }

        // Once per sample with our own leftExpander.consumerMessage, which only we touch during process().
        // `quietSamples`: clear the screen after this many samples without a valid message.
        void process(dbug::Message* consumer, bool hasNeighbour, long quietSamples) {
            if (!hasNeighbour) {
                if (screen.state != DBugScreen::NO_NEIGHBOUR) {
                    screen.clear(DBugScreen::NO_NEIGHBOUR);
                    dirty = true;
                }
                return;
            }
            if (screen.state == DBugScreen::NO_NEIGHBOUR) {
                screen.clear(DBugScreen::WAITING);
                samplesSinceMessage = 0;
                dirty = true;
            }

            bool headerOk = dbug::validateHeader(consumer) == dbug::Status::OK;
            if (headerOk && consumer->fresh == 0) {
                // Nothing new.
                if (screen.state != DBugScreen::WAITING && ++samplesSinceMessage > quietSamples) {
                    screen.clear(DBugScreen::WAITING);
                    dirty = true;
                }
                return;
            }
            if (!consumer)
                return;

            dbug::Status status = dbug::decode(consumer, screen.lines, &screen.lineCount);
            if (status == dbug::Status::OK) {
                screen.state = DBugScreen::SHOWING;
                screen.rejected = dbug::Status::OK;
            } else {
                screen.clear(DBugScreen::REJECTED);
                screen.rejected = status;
            }
            samplesSinceMessage = 0;
            dirty = true;
            // Mark it read and repair the header, so that once Rack flips it back to the producer side a sender
            // finds a valid, empty buffer.
            dbug::init(consumer);
        }
    };
}  // namespace captainssounds
