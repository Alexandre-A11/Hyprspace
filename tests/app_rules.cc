#include "AppRules.hpp"

#include <cstdio>
#include <set>

using namespace Hyprspace::AppRules;

static int failures = 0;
#define CHECK(x)                                                                                                                                                                   \
    do {                                                                                                                                                                           \
        if (!(x)) {                                                                                                                                                                \
            std::printf("line %d: %s\n", __LINE__, #x);                                                                                                                            \
            ++failures;                                                                                                                                                            \
        }                                                                                                                                                                          \
    } while (0)

int main() {
    CHECK(parse("").clean && parse("").rules.empty());

    // Hand-written text may use spaces and a trailing separator.
    const auto hand = parse(" firefox = own ; mpv=here; discord = group:Chat ;");
    CHECK(hand.clean && hand.rules.size() == 3);
    CHECK(hand.rules[0].app == "firefox" && hand.rules[0].placement == Placement::Own);
    CHECK(hand.rules[1].placement == Placement::Here);
    CHECK(hand.rules[2].placement == Placement::Group && hand.rules[2].group == "Chat");
    CHECK(format(hand.rules) == "firefox=own;mpv=here;discord=group:Chat");

    // Any class or group name survives a round trip as plain ASCII.
    const std::vector<Rule> odd{{"a=b;c%20 \"d\"\\", Placement::Own, ""}, {"Minecraft 1.21", Placement::Group, "Diversão & jogos"}};
    const auto              text = format(odd);
    CHECK(text.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-%=;:") == std::string::npos);
    const auto back = parse(text);
    CHECK(back.clean && back.rules.size() == 2);
    CHECK(back.rules[0].app == odd[0].app && back.rules[1].app == odd[1].app && back.rules[1].group == odd[1].group);

    // Broken items are ignored without losing the good ones.
    for (const char* bad : {"x", "x=", "=own", "x=other", "x=group:", "x=group: ", "x%2=own", "x%zz=own", "x%0A=own", "firefox=here"}) {
        const auto p = parse(std::string("firefox=own;") + bad + ";mpv=here");
        CHECK(!p.clean && p.rules.size() == 2);
        CHECK(p.rules[0].placement == Placement::Own && p.rules[1].app == "mpv");
    }
    std::string many;
    for (size_t i = 0; i < MAX_RULES + 5; ++i)
        many += "app" + std::to_string(i) + "=own;";
    CHECK(!parse(many).clean && parse(many).rules.size() == MAX_RULES);
    CHECK(!parse(std::string(MAX_APP + 1, 'a') + "=own").clean);

    CHECK(find(hand.rules, "Firefox") == &hand.rules[0]);
    CHECK(!find(hand.rules, "fire") && !find(hand.rules, ""));

    const auto free = [](std::set<int64_t> taken) { return [taken](int64_t id) { return !taken.count(id); }; };
    CHECK(nextFree(1, 1000, free({1})) == 2);
    CHECK(nextFree(1, 1000, free({1, 2, 3, 5})) == 4);
    CHECK(nextFree(3, 1000, free({2, 3})) == 4);          // never backwards while there is room ahead
    CHECK(nextFree(1002, 1000, free({1002, 1003})) == 1004); // second monitor
    CHECK(nextFree(9, 5, free({6, 8, 9, 10})) == 7);      // split monitors wrap inside their block
    CHECK(nextFree(10, 5, free({7, 8, 9, 10})) == 6);
    CHECK(nextFree(6, 5, free({6, 7, 8, 9, 10})) == 0);
    CHECK(nextFree(0, 1000, free({})) == 0 && nextFree(1, 1, free({})) == 0);

    if (!failures)
        std::puts("app rules: ok");
    return failures != 0;
}
