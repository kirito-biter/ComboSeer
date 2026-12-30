#include <entities/selfplay_medicines.h>
#include <fsm/battle_signature.h>
#include <nlohmann/json.hpp>
#include <fsm/local_battle_control.h>
#include <server/battle_init.h>
#include <server/legal_actions.h>

#include <charconv>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace {
struct Options {
    std::string lineup;
    unsigned int from = 0;
    unsigned int count = 1;
    int rounds = 50;
    int special_count = selfplay::kSpecialCount;
    int regular_count = selfplay::kRegularCount;
    std::optional<unsigned int> special_cap;
    bool fresh = false;
    bool signatures = false;
};

Options parse(int argc, char** argv) {
    Options opt;
    for (int i = 1; i < argc; ++i) {
        std::string_view key = argv[i];
        if (key == "--fresh") opt.fresh = true;
        else if (key == "--signatures") opt.signatures = true;
        else {
            if (++i == argc) throw std::invalid_argument("missing value for " + std::string(key));
            std::string_view value = argv[i];
            auto number = [&](auto& target) {
                const auto* end = value.data() + value.size();
                auto [pos, ec] = std::from_chars(value.data(), end, target);
                if (ec != std::errc{} || pos != end)
                    throw std::invalid_argument("invalid number for " + std::string(key));
            };
            if (key == "--lineup") opt.lineup = value;
            else if (key == "--from") number(opt.from);
            else if (key == "--count") number(opt.count);
            else if (key == "--max-rounds") number(opt.rounds);
            else if (key == "--special-count") number(opt.special_count);
            else if (key == "--regular-count") number(opt.regular_count);
            else if (key == "--special-cap") number(opt.special_cap.emplace());
            else throw std::invalid_argument("unknown option " + std::string(key));
        }
    }
    if (opt.lineup.empty() || opt.rounds <= 0 || !opt.count ||
        opt.special_count < 0 || opt.regular_count < 0 ||
        opt.count - 1 > std::numeric_limits<unsigned int>::max() - opt.from)
        throw std::invalid_argument("expected a lineup, positive round limit and valid seed range");
    return opt;
}

BattleCreateRequest load_lineup(const Options& opt) {
    const auto& path = opt.lineup;
    std::ifstream input(path);
    if (!input) throw std::runtime_error("cannot open " + path);
    std::ostringstream json;
    json << input.rdbuf();
    BattleCreateRequest req;
    std::string error;
    if (!server::decode_lineup_json(json.str(), req, error)) throw std::invalid_argument(error);
    if (req.boss_challenge || !req.standby_pet_ids[0].empty() ||
        !req.standby_pet_ids[1].empty())
        throw std::invalid_argument("local battles do not support bossChallenge or standby");
    // 未指定的一侧用参数化巅峰库存；显式空对象表示该侧不带药。
    const auto doc = nlohmann::json::parse(json.str());
    if (!doc.contains("pvp")) req.pvp_battle = true;
    for (int side = 0; side < 2; ++side) {
        if (!doc.contains("medicines") || !doc.at("medicines").contains(side ? "side2" : "side1"))
            req.medicines[side] = selfplay::peak_stock(opt.special_count, opt.regular_count);
    }
    return req;
}

using Teams = std::array<SeerRobot, 2>;
Teams build_teams(const BattleCreateRequest& req) {
    return {SeerRobotFactory::create_robot(req.side1, req.medicines[0], req.equip_item_ids[0]),
            SeerRobotFactory::create_robot(req.side2, req.medicines[1], req.equip_item_ids[1])};
}

// 策略替换点。状态与合法集合只借用至本次提交，策略随机流独立于对局。
BattleInput choose_action(const BattleContext&, int player, const server::LegalActions& legal,
                          SbsRng& rng) {
    if (!legal.can_act) throw std::runtime_error("cannot act: " + legal.reason);
    std::vector<BattleInput> choices;
    if (legal.can_skip) choices.push_back({player, BattleCloneAction::Skip, -1});
    for (const auto& s : legal.skills)
        if (s.usable) choices.push_back({player, BattleCloneAction::SelectSkill, s.index});
    for (const auto& p : legal.pets)
        if (p.usable) choices.push_back({player, BattleCloneAction::ChoosePet, p.slot});
    for (const auto& m : legal.medicines)
        if (m.usable) choices.push_back({player, BattleCloneAction::UseMedicine, m.index});
    if (choices.empty()) throw std::runtime_error("no legal action at input wait");
    return choices[rng.next() % choices.size()];
}

void play(const Teams& teams, bool pvp, unsigned int seed, const Options& opt, std::ostream& out) {
    LocalBattleControl control;
    const auto opened = control.start(teams, seed, opt.rounds, true, pvp);
    if (!opened) throw std::runtime_error(opened.error);
    SbsRng rng(seed);
    std::array<unsigned int, 2> used{}, special{}, skips{};
    std::vector<std::uint64_t> signatures;
    for (;;) {
        const auto& ctx = *control.context(opened.id);
        if (ctx.effect_arg_faulted) throw std::runtime_error("effect argument fault");
        if (opt.signatures) signatures.push_back(sbs::battle_signature(ctx, rng));
        if (ctx.currentState == State::FINISHED) {
            if (!ctx.finish_flag) throw std::runtime_error("missing terminal settlement");
            const int a = ctx.settlement_alive_count(0), b = ctx.settlement_alive_count(1);
            // ROUND_COMPLETION 才递增 roundCount，团灭的当回合还未递增。
            const bool cap = ctx.roundCount >= opt.rounds;
            const int winner = cap ? (a == b ? -1 : a > b ? 0 : 1)
                                   : (a && !b ? 0 : b && !a ? 1 : -1);
            out << seed << ',' << winner << ',' << (cap ? ctx.roundCount : ctx.roundCount + 1)
                << ',' << (cap ? "round_limit" : "wipeout") << ',' << a << ',' << b;
            for (auto totals : {used, special, skips}) out << ',' << totals[0] << ',' << totals[1];
            if (opt.signatures) {
                char sep = ',';
                for (auto h : signatures) { out << sep << h; sep = '|'; }
            }
            out << '\n';
            return;
        }
        const int player = ctx.current_player_id_;
        auto legal = server::compute_legal_actions(ctx, player);
        if (opt.special_cap && special[player] >= *opt.special_cap) {
            for (auto& m : legal.medicines)
                if (selfplay::special_item(m.item_id)) m.usable = false;
        }
        const auto input = choose_action(ctx, player, legal, rng);
        const auto result = control.submit(opened.id, input.player, input.action, input.index);
        if (!result.primary) throw std::runtime_error(result.primary.error);
        if (input.action == BattleCloneAction::Skip) ++skips[player];
        if (input.action == BattleCloneAction::UseMedicine) {
            const auto& m = legal.medicines.at(input.index);
            const auto& stock = control.context(opened.id)->seerRobot[player].medicines;
            if (stock.at(m.item_id) != m.count - 1) throw std::runtime_error("medicine not consumed");
            ++used[player];
            if (selfplay::special_item(m.item_id)) ++special[player];
        }
    }
}

// 引擎向 cout 写运行日志，CSV 独用原输出流。
struct Discard : std::streambuf {
    int_type overflow(int_type ch) override { return traits_type::not_eof(ch); }
    std::streamsize xsputn(const char*, std::streamsize n) override { return n; }
};
}  // namespace

int main(int argc, char** argv) {
    Discard logs;
    std::ostream csv(std::cout.rdbuf(&logs));
    int status = 0;
    std::optional<unsigned int> seed;
    try {
        const Options opt = parse(argc, argv);
        const auto request = load_lineup(opt);
        if (!PetFactory::initialize_runtime_data()) throw std::runtime_error("runtime data unavailable");
        for (const auto& stock : request.medicines) {
            for (const auto& [id, count] : stock) {
                if (!official_data::OfficialDataStore::instance().repository().load_battle_item(id))
                    throw std::invalid_argument("Unknown battle item: " + std::to_string(id));
            }
        }
        std::optional<Teams> cached;
        if (!opt.fresh) cached.emplace(build_teams(request));
        csv.exceptions(std::ios::badbit | std::ios::failbit);
        csv << "seed,winner,rounds,reason,alive0,alive1,used0,used1,special0,special1,skip0,skip1"
            << (opt.signatures ? ",battle_signature\n" : "\n");
        for (unsigned int i = 0; i < opt.count; ++i) {
            seed = opt.from + i;
            if (cached) play(*cached, request.pvp_battle, *seed, opt, csv);
            else play(build_teams(request), request.pvp_battle, *seed, opt, csv);
        }
        csv.flush();
    } catch (const std::exception& e) {
        std::cerr << "sim_selfplay ";
        if (seed) std::cerr << "seed=" << *seed << ' ';
        std::cerr << e.what() << '\n';
        status = 1;
    }
    std::cout.rdbuf(csv.rdbuf());
    return status;
}
