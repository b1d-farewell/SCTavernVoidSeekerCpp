#pragma once
#include <string>
#include <vector>
#include <map>
#include <set>

constexpr int CLOSE_THRESHOLD = 200;

enum class Race {
    Protess,
    Zerg,
    Terran,
    Neutral
};

struct Card {
    std::string id;
    Race race;
    int level;
    int number;
    int value;
    bool isCoreSet;
    
    Card() : race(Race::Protess), level(1), number(0), value(0), isCoreSet(false) {}
    Card(std::string id_, Race race_, int level_, int number_, int value_, bool isCore = false)
        : id(id_), race(race_), level(level_), number(number_), value(value_), isCoreSet(isCore) {}
};

struct GuessRecord {
    std::string cardId;
    bool gotShadow;  // true = close, false = not_close
    
    GuessRecord(std::string id, bool shadow) : cardId(id), gotShadow(shadow) {}
};

class CardGame {
public:
    CardGame();
    
    // Card management
    void LoadCards(const std::vector<Card>& cards);
    void ClearCards();
    const std::vector<Card>& GetAllCards() const { return allCards_; }
    const Card* FindCard(const std::string& id) const;
    
    // Guess management
    void AddGuess(const std::string& cardId, bool gotShadow);
    void RemoveGuess(int index);
    void ClearGuesses();
    const std::vector<GuessRecord>& GetGuesses() const { return guesses_; }
    
    // Filtering
    std::vector<Card> GetFilteredCards(const std::string& race, int level) const;
    std::set<std::string> GetAvailableRaces() const;
    std::set<int> GetAvailableLevels(const std::string& race = "") const;
    
    // Candidate calculation
    std::vector<Card> GetCandidates() const;
    bool IsCandidateConsistent(const Card& candidate) const;
    
    // Sorting
    enum class SortBy {
        Race,
        Number,
        Value
    };
    void SetSortBy(SortBy sort) { sortBy_ = sort; }
    SortBy GetSortBy() const { return sortBy_; }
    std::vector<Card> SortCards(const std::vector<Card>& cards) const;
    
    // Helper
    static bool IsClose(const Card& a, const Card& b);
    static std::string RaceToString(Race race);
    static Race StringToRace(const std::string& str);
    
private:
    std::vector<Card> allCards_;
    std::vector<GuessRecord> guesses_;
    SortBy sortBy_;
};
