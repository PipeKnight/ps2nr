#pragma once
// PS2_DISC_BESIDE=1: the disc image is read beside the game. Without it a read runs on the game's own thread, and the picture and the sound stand still
// until the system delivers: a hard disk that slept needs seconds, a virus scanner or a network folder can take long as well. With the setting a thread of
// its own starts the read when the game asks for it, and where the game reads on in a row (films, loading, music) it stays ahead: by as much as the row is
// long already, and 4 MB at most. Most rows of a loading screen end after a few requests, and a lead of megabytes from the start would read many times what
// the game wants. Several rows go on side by side, because a game plays music from one place while it loads from another.
//
// The game never hears "not yet": if the bytes are still not there when it needs them, it waits as it does without the setting. A game that reads a film
// hangs for ever otherwise, when its decoder has run empty and nobody looks at the finished read any more. So the game sees exactly what it sees without
// the setting, and recorded drives repeat.
#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <list>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

namespace ps2::disc {

class Beside {
public:
    using Read = std::function<std::size_t(std::uint64_t offset, void *out, std::size_t size)>;

    explicit Beside(Read read, std::uint64_t image_size = ~0ull, std::size_t ahead = std::size_t{4} << 20)
        : read_(std::move(read)), image_size_(image_size), ahead_(ahead), thread_([this] { work(); }) {}
    Beside(const Beside &) = delete;
    Beside &operator=(const Beside &) = delete;
    ~Beside() {
        {
            const std::lock_guard lock(mutex_);
            stopping_ = true;
        }
        wake_.notify_one();
        thread_.join();
    }

    // The game asked for these bytes, or will ask for them next, and gets them a little later.
    void announce(std::uint64_t offset, std::size_t size) {
        if (!size || offset >= image_size_) return;
        const std::lock_guard lock(mutex_);
        const auto goes_on = [&](const Row &r) { return r.used && offset <= r.at && r.at - offset <= kSector; };  // a file's pieces can share a sector
        auto row = std::find_if(rows_.begin(), rows_.end(), goes_on);
        const bool on = row != rows_.end();
        if (!on) row = std::min_element(rows_.begin(), rows_.end(), [](const Row &a, const Row &b) { return a.used < b.used; });
        const int number = static_cast<int>(row - rows_.begin());
        row->used = ++clock_;
        if (!on) row->start = offset;
        row->at = offset + size;
        row->fetched = on ? std::max(row->fetched, row->at) : row->at;
        // What the game has left behind is dropped, and all of a row that has to make room. The one that is being read stays.
        jobs_.remove_if([&](const Job &j) { return j.state != State::reading && j.row == number && (!on || j.offset + j.size <= offset); });
        // before everything that is only fetched ahead, also where it was among that
        const auto first_ahead = [this] { return std::find_if(jobs_.begin(), jobs_.end(), [](const Job &j) { return j.state == State::waiting && !j.asked; }); };
        for (const Part &p : missing(offset, size)) jobs_.insert(first_ahead(), Job{p.offset, p.size, number, true});
        for (auto job = first_ahead(); job != jobs_.end();) {
            const auto here = job++;
            if (here->state != State::waiting || here->asked || here->offset >= offset + size || here->offset + here->size <= offset) continue;
            here->asked = true;
            jobs_.splice(first_ahead(), jobs_, here);
        }
        // In pieces of 64 KB or more: a game that reads single sectors would otherwise have thousands of requests in the list.
        const std::size_t lead = static_cast<std::size_t>(std::min<std::uint64_t>(row->at - row->start, ahead_)), piece = size * std::max<std::size_t>(1, std::min({kPiece, ahead_ / 16, lead}) / size);
        if (on)
            for (const std::uint64_t end = std::min(row->at + lead, image_size_); row->fetched + piece <= end; row->fetched += piece)
                for (const Part &p : missing(row->fetched, piece)) jobs_.push_back(Job{p.offset, p.size, number, false});
        wake_.notify_one();
    }

    // The bytes: from finished requests, and what those do not hold from the image at once. A film may ask for another amount each time, so a request often
    // ends in the middle of a piece; nothing that is here already is read again. Only one thread reads the image at a time.
    std::size_t read(std::uint64_t offset, void *out, std::size_t size) {
        std::uint8_t *const to = static_cast<std::uint8_t *>(out);
        std::vector<Part> rest;
        {
            std::unique_lock lock(mutex_);
            rest = take(offset, to, size);
            if (rest.empty()) return size;
            waiting_ = true;  // the thread begins nothing new
            idle_.wait(lock, [this] { return !reading_; });
            rest = take(offset, to, size);  // some of it was just being read
            for (Job &j : jobs_)  // what had not begun needs no second read, and only the end of a piece that goes on behind this request
                if (j.state == State::waiting && offset <= j.offset && j.offset < offset + size) {
                    const std::uint64_t end = j.offset + j.size;
                    j.offset = std::min(end, offset + size);
                    j.size = static_cast<std::size_t>(end - j.offset);
                }
            jobs_.remove_if([](const Job &j) { return !j.size; });
        }
        std::size_t got = size;
        for (const Part &p : rest) {
            const std::size_t n = read_(p.offset, to + (p.offset - offset), p.size);
            if (n == p.size) continue;
            got = static_cast<std::size_t>(p.offset - offset) + n;  // the image ends here
            break;
        }
        {
            const std::lock_guard lock(mutex_);
            waiting_ = false;
        }
        wake_.notify_one();
        return got;
    }

    // Everything asked for and everything ahead has been read. For tests, which would have to guess it from the time otherwise.
    bool idle() {
        const std::lock_guard lock(mutex_);
        return std::all_of(jobs_.begin(), jobs_.end(), [](const Job &j) { return j.state == State::done; });
    }

private:
    enum class State { waiting, reading, done };
    static constexpr std::size_t kPiece = std::size_t{64} << 10, kLarge = std::size_t{1} << 20, kSector = 2048;
    struct Job {
        std::uint64_t offset;
        std::size_t size;
        int row;
        bool asked;  // by the game, not only fetched ahead
        std::size_t got = 0;
        State state = State::waiting;
        std::vector<std::uint8_t> data = {};
    };
    struct Part {
        std::uint64_t offset;
        std::size_t size;
    };
    struct Row {
        std::uint64_t start = 0, at = 0, fetched = 0, used = 0;  // where it began, where the game's last request ended, up to where its row is fetched, when it was last used (0: never)
    };

    // The parts of these bytes that no request has, whatever its state.
    std::vector<Part> missing(std::uint64_t offset, std::size_t size) const {
        return parts(offset, size, [](const Job &j) { return j.size; }, [](const Job &, std::uint64_t, std::size_t) {});
    }

    // Goes through these bytes: found() for each part that a request has (length() of its bytes count), and back come the parts that none has.
    template <class Length, class Found> std::vector<Part> parts(std::uint64_t offset, std::size_t size, Length length, Found found) const {
        std::vector<Part> none;
        const std::uint64_t end = offset + size;
        for (std::uint64_t at = offset; at < end;) {
            std::uint64_t next = end;  // where the next request begins
            const Job *job = nullptr;
            for (const Job &j : jobs_) {
                const std::size_t n = length(j);
                if (j.offset <= at && at < j.offset + n) {
                    job = &j;
                    next = std::min<std::uint64_t>(j.offset + n, end);
                    break;
                }
                if (n && at < j.offset) next = std::min(next, j.offset);
            }
            if (job) found(*job, at, static_cast<std::size_t>(next - at));
            else none.push_back(Part{at, static_cast<std::size_t>(next - at)});
            at = next;
        }
        return none;
    }

    // Copies what finished requests have, and says what they do not have. A read that came back short counts as far as it got.
    std::vector<Part> take(std::uint64_t offset, std::uint8_t *out, std::size_t size) {
        std::vector<Part> rest = parts(offset, size, [](const Job &j) { return j.state == State::done ? j.got : 0; },
                                       [&](const Job &j, std::uint64_t at, std::size_t n) { std::memcpy(out + (at - offset), j.data.data() + (at - j.offset), n); });
        // A piece that was used up goes when the game reads on. A very large one goes at once: the game may never come back to this row.
        if (rest.empty()) jobs_.remove_if([&](const Job &j) { return j.state == State::done && j.size >= kLarge && j.offset + j.size <= offset + size; });
        return rest;
    }

    void work() {
        std::unique_lock lock(mutex_);
        for (;;) {
            const auto next = [this] { return std::find_if(jobs_.begin(), jobs_.end(), [](const Job &j) { return j.state == State::waiting; }); };
            wake_.wait(lock, [&] { return stopping_ || (!waiting_ && next() != jobs_.end()); });
            if (stopping_) return;
            const auto job = next();
            job->state = State::reading;  // from now on nobody else removes it
            reading_ = true;
            lock.unlock();
            job->data.resize(job->size);
            const std::size_t got = read_(job->offset, job->data.data(), job->size);
            lock.lock();
            job->got = got;
            job->state = State::done;
            reading_ = false;
            idle_.notify_one();
        }
    }

    Read read_;
    std::uint64_t image_size_, clock_ = 0;
    std::size_t ahead_;
    std::array<Row, 4> rows_;
    std::mutex mutex_;
    std::condition_variable wake_, idle_;
    std::list<Job> jobs_;
    bool stopping_ = false, waiting_ = false, reading_ = false;
    std::thread thread_;  // last: it uses everything above
};

}  // namespace ps2::disc
