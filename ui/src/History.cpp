#include "History.h"
#include <algorithm>

namespace {
constexpr int kMaxSessions = 100; // las que se leen; los archivos no se borran
// "2026-12-30 22:41:05", hora local. fromISO8601 la tomaría por UTC.
juce::Time parse(const juce::String& s) {
    if (s.length() != 19 || !s.containsOnly("0123456789-: ")) return {};
    const auto n = [&](int from, int to) { return s.substring(from, to).getIntValue(); };
    return juce::Time(n(0, 4), n(5, 7) - 1, n(8, 10), n(11, 13), n(14, 16), n(17, 19));
}
juce::String clean(const juce::String& text) { return text.replaceCharacters("\t\r\n", "   "); }
}

History::History(juce::File folder) : folder_(std::move(folder)) {
    auto files = folder_.findChildFiles(juce::File::findFiles, false, "*.txt");
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.getFileName() > b.getFileName(); });
    for (int i = 0; i < std::min(kMaxSessions, files.size()); ++i) {
        Session session{files[i], {}};
        juce::StringArray lines;
        files[i].readLines(lines);
        for (const auto& line : lines) {
            const auto f = juce::StringArray::fromTokens(line, "\t", "");
            const auto time = parse(f[0]);
            if (f.size() < 7 || time.toMilliseconds() == 0 || !juce::File::isAbsolutePath(f[6])) continue;
            session.entries.push_back({time, f[1] == "B" ? 1 : 0, f[3], f[2], f[4].getDoubleValue(), f[5], juce::File(f[6])});
        }
        if (!session.entries.empty()) sessions_.push_back(std::move(session));
    }
}

bool History::add(const Entry& e) {
    if (!started_) {
        sessions_.insert(sessions_.begin(), {folder_.getNonexistentChildFile(e.time.formatted("%Y-%m-%d %H.%M"), ".txt"), {}});
        started_ = true;
    }
    auto& session = sessions_.front();
    session.entries.push_back(e);
    juce::String text;
    if (!session.file.existsAsFile())
        text << juce::String::fromUTF8("\xef\xbb\xbf") << juce::String::fromUTF8("Hora\tDeck\tArtista\tTítulo\tBPM\tTono\tArchivo\r\n");
    text << e.time.formatted("%Y-%m-%d %H:%M:%S") << "\t" << (e.deck == 0 ? "A" : "B") << "\t" << clean(e.artist) << "\t" << clean(e.title)
         << "\t" << (e.bpm > 0.0 ? juce::String(e.bpm, 2) : juce::String()) << "\t" << e.key << "\t" << e.file.getFullPathName() << "\r\n";
    return folder_.createDirectory().wasOk() && session.file.appendText(text, false, false, nullptr);
}

bool History::playedNow(const juce::File& track) const {
    if (!started_) return false;
    const auto& played = sessions_.front().entries;
    return std::any_of(played.begin(), played.end(), [&](const Entry& e) { return e.file == track; });
}
