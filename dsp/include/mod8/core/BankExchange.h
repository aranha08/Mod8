#pragma once

#include "mod8/core/SpscQueue.h"

#include <atomic>
#include <memory>

namespace mod8
{

// Hands editable data (pattern banks, plugin state snapshots) from the
// message thread to the audio thread without locks or audio-thread
// allocation. "Latest wins": if several versions are submitted before the
// audio thread runs (e.g. while the host is not playing), only the newest
// is taken; the skipped ones are freed on the message thread.
//  - message thread: submit() a new heap copy, collectGarbage() old ones
//  - audio thread:   update() once per block, then active()
template <typename Bank>
class BankExchange
{
public:
    explicit BankExchange (std::unique_ptr<Bank> initial) : current (initial.release()), latestBank (current) {}

    ~BankExchange()
    {
        delete pending.exchange (nullptr);
        Bank* b = nullptr;
        while (retired.pop (b))
            delete b;
        delete current;
    }

    BankExchange (const BankExchange&) = delete;
    BankExchange& operator= (const BankExchange&) = delete;

    // ----- message thread
    bool submit (std::unique_ptr<Bank> bank) noexcept
    {
        if (bank == nullptr)
            return false;
        latestBank = bank.get();
        // The audio thread never saw a bank it did not take out of
        // `pending`, so a replaced pending bank is safe to delete here.
        delete pending.exchange (bank.release());
        return true;
    }

    void collectGarbage() noexcept
    {
        Bank* b = nullptr;
        while (retired.pop (b))
            delete b;
    }

    const Bank& latest() const noexcept { return *latestBank; }

    // ----- audio thread
    void update() noexcept
    {
        if (pending.load (std::memory_order_acquire) == nullptr)
            return;
        // Only take the new bank if the old one can be handed back for
        // deletion (the queue is only full if the GUI stopped collecting).
        if (! retired.push (current))
            return;
        Bank* next = pending.exchange (nullptr);
        if (next == nullptr)
        {
            // Raced with nothing to take: undo the retire by keeping current.
            // (Cannot happen: only this thread empties `pending`.)
            return;
        }
        current = next;
    }

    const Bank& active() const noexcept { return *current; }

private:
    Bank* current = nullptr;
    Bank* latestBank = nullptr;
    std::atomic<Bank*> pending { nullptr };
    SpscQueue<Bank*, 64> retired;
};

} // namespace mod8
