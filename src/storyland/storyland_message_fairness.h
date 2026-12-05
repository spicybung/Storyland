#pragma once

// Keep the editor responsive when a world preview frame takes longer than its
// budget, while still giving the preview regular opportunities to render.
class StorylandMessageFairness {
public:
    bool prioritizeInput(bool liveTestActive, bool frameDue) const {
        return !liveTestActive && frameDue && inputMessages_ < maxInputMessages;
    }

    void dispatchedInput() {
        if (inputMessages_ < maxInputMessages) ++inputMessages_;
    }

    void renderedFrame() { inputMessages_ = 0; }
    void reset() { inputMessages_ = 0; }

private:
    static constexpr unsigned maxInputMessages = 8;
    unsigned inputMessages_ = 0;
};
