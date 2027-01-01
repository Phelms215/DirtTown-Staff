// The people one hires: who applies, what they can do, what they cost. No game and no money in here: what is owed is asked for, and may be refused.
#pragma once
#include "../base/rest.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace work {
constexpr double SHIFT = 8;                                        // hours of work in a day
constexpr int BEST = 5;
struct Person {
    uint32_t id = 0;
    std::string name;
    int skill = 1;                                                 // 1 to 5: how fast they drive
    double wage = 20;                                              // dollars an hour of work
    double worked = 0;                                             // hours, all together
    double paid = 0;                                               // up to which of those
    double learns = 0;                                             // hours left of their training. They do not work meanwhile
    int missed = 0;                                                // hours in a row that were not paid
};
double Pace(int skill);                                            // the share of a truck's speed they drive with
double Training(const Person& p);                                  // dollars for the next step. 0: they know it all
constexpr double TRAINS = 4;                                       // hours it takes

class Crew {
public:
    double hour = 0;                                               // hours of work since the crew was founded
    std::string mark;                                              // of this crew alone: part of the number of each payment, so one is never taken twice
    const std::vector<Person>& Hired() const { return hired; }
    const std::vector<Person>& Asking();                           // who applies today
    const Person* Find(uint32_t id) const;
    bool Hire(uint32_t id);
    bool Fire(uint32_t id);
    using Pay = std::function<bool(const std::string& id, double dollars, const std::string& why)>;       // false: not paid
    bool Train(uint32_t id, const Pay& pay);
    struct News { enum What { UNPAID, QUIT, LEARNED } what; Person who; };
    // hours went by. busy: who works. Nobody is paid for standing about
    std::vector<News> Pass(double hours, const std::function<bool(uint32_t)>& busy, const Pay& pay);
    double Owed() const;                                           // dollars for hours not paid yet
    base::Data Save() const;
    void Load(base::Data d);                                       // what it does not know, or cannot read, goes back into the file as it was
private:
    Person* Get(uint32_t id);
    std::vector<Person> hired, asking; int day = -1; uint32_t next = 1; std::vector<std::string> gone;      // gone: names that were hired from today's list
    base::Rest rest; base::Table top;
    int steps = 0;                                                 // trainings paid, for their numbers
};
}
