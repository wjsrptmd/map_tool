#include "BattleRules.hpp"
#include "BattleSkills.hpp"
#include "BattleResolver.hpp"
#include "BattleSession.hpp"
#include "../model/PartyMember.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <fstream>

namespace maptool
{
namespace
{
using Json = nlohmann::json;
void fields(const Json& row, std::initializer_list<std::string_view> allowed, const std::string& at)
{
	if (!row.is_object()) fail(at + " must be an object");
	for (const auto& item : row.items())
		if (std::find(allowed.begin(), allowed.end(), item.key()) == allowed.end())
			fail(at + "." + item.key() + " is unknown");
}

int read(const Json& row, const char* name, int low, int high, int fallback = 0)
{
	if (!row.contains(name)) return fallback;
	const auto& value = row.at(name);
	if (!value.is_number_integer() || (value.is_number_unsigned() && value.get<std::uint64_t>() > INT32_MAX)
		|| value.get<std::int64_t>() < low || value.get<std::int64_t>() > high)
		fail(std::string(name) + " must be an integer in " + std::to_string(low) + ".." + std::to_string(high));
	return value.get<int>();
}

void chance(const Json& row, BattleRules::Chance& c, const std::string& path)
{
	c.base = read(row, "base", 0, 100, c.base);
	c.side = read(row, "side", -100, 100, c.side);
	c.rear = read(row, "rear", -100, 100, c.rear);
	c.minimum = read(row, "min", 0, 100, c.minimum);
	c.maximum = read(row, "max", 0, 100, c.maximum);
	if (c.minimum > c.maximum) fail(path + ".min exceeds max");
}

BattleRules::Profile parseProfile(const Json& row, const std::string& path)
{
	fields(row, {"base", "attributes", "accuracy", "evasion", "critical", "criticalResistance",
		"physicalImmune", "magicImmune"}, path);
	BattleRules::Profile p;
	p.accuracy = read(row, "accuracy", -100, 100);
	p.evasion = read(row, "evasion", -100, 100);
	p.critical = read(row, "critical", -100, 100);
	p.criticalResistance = read(row, "criticalResistance", -100, 100);
	p.physicalImmune = row.value("physicalImmune", false);
	p.magicImmune = row.value("magicImmune", false);
	if (row.contains("base"))
	{
		const auto& base = row.at("base");
		fields(base, {"maxHp", "maxMp", "attack", "defense", "magic", "resistance"}, path + ".base");
		if (base.size() != 6) fail(path + ".base needs all six stats");
		auto& b = p.base.emplace();
		b.maxHp = read(base, "maxHp", 1, INT32_MAX);
		b.maxMp = read(base, "maxMp", 0, INT32_MAX);
		b.attack = read(base, "attack", 0, INT32_MAX);
		b.defense = read(base, "defense", 0, INT32_MAX);
		b.magic = read(base, "magic", 0, INT32_MAX);
		b.resistance = read(base, "resistance", 0, INT32_MAX);
	}
	if (row.contains("attributes"))
	{
		if (!p.base) fail(path + ".attributes requires base");
		const auto& a = row.at("attributes");
		fields(a, {"str", "agi", "vit", "end", "int", "wil", "heart", "ward"}, path + ".attributes");
		p.attributes = CombatAttributes{ read(a, "str", 0, INT32_MAX), read(a, "agi", 0, INT32_MAX),
			read(a, "vit", 0, INT32_MAX), read(a, "end", 0, INT32_MAX), read(a, "int", 0, INT32_MAX),
			read(a, "wil", 0, INT32_MAX), read(a, "heart", 0, INT32_MAX), read(a, "ward", 0, INT32_MAX) };
	}
	return p;
}
}

int BattleUnit::stat(BattleStat key) const noexcept
{
	// Always derive from the original value so opposite effects and expiry are reversible.
	std::int64_t initial = 0;
	switch (key)
	{
	case BattleStat::Attack: initial = base.attack; break;
	case BattleStat::Defense: initial = base.defense; break;
	case BattleStat::Magic: initial = std::int64_t(base.magic) + magicBonus; break;
	case BattleStat::Resistance: initial = base.resistance; break;
	case BattleStat::Agility: initial = attributes.agility; break;
	case BattleStat::Move: initial = std::int64_t(base.move) + traitMove; break;
	case BattleStat::Evasion: initial = std::int64_t(base.evasion) + evasionBonus; break;
	case BattleStat::Critical: initial = base.critical; break;
	case BattleStat::StatusResistance: initial = base.statusResistance; break;
	default: break;
	}
	std::int64_t flat = key == BattleStat::Move ? moveBonus : 0, percent = 0;
	for (const auto& [id, effect] : statuses)
	{
		if (key == BattleStat::Move)
		{
			if (effect.immobilize) return 0;
			flat -= effect.movePenalty;
		}
		const auto it = effect.modifiers.find(key);
		if (it == effect.modifiers.end()) continue;
		flat += it->second.flat * effect.stacks;
		percent += it->second.percent * effect.stacks;
	}
	const auto scaled = initial * percent;
	const auto total = initial + flat + (scaled + (scaled < 0 ? -50 : 50)) / 100;
	return static_cast<int>(std::clamp<std::int64_t>(total, key < BattleStat::Accuracy ? 0 : INT32_MIN, INT32_MAX));
}

void BattleRules::readStatusModifiers(StatusModifiers& out, const Json& row, const std::string& path) const
{
	fields(row, {"accuracy","resistance"}, path);
	for (const auto& [kind, values] : row.items())
	{
		if (!values.is_object()) fail(path + "." + kind + " must be an object");
		auto& map = kind == "accuracy" ? out.accuracy : out.resistance;
		for (const auto& [tag, value] : values.items())
		{
			if (tag != "*" && !statuses.contains(tag)) fail(path + "." + kind + " unknown status " + tag);
			map[tag] = read(values, tag.c_str(), -100, 100);
		}
	}
}

void BattleRules::loadStatuses(const std::filesystem::path& file, bool training)
{
	if (!std::filesystem::exists(file)) return;
	try
	{
		std::ifstream input(file);
		if (!input) fail("cannot open file");
		const auto root = Json::parse(input);
		fields(root, {"version","campaign","training","definitions","characters"}, "statuses");
		if (read(root,"version",1,1) != 1) fail("unsupported version");
		if (!root.value(training ? "training" : "campaign",false)) return;
		const auto& definitions = root.at("definitions");
		if (!definitions.is_object() || definitions.empty()) fail("expected status definitions");
		for (const auto& [id, row] : definitions.items())
		{
			if (id.empty() || id == "*") fail("invalid status ID");
			fields(row, {"chance","turns","skip","silence","immobilize","damagePerTurn","movePenalty","flat","percent","maxStacks",
				"removable","removalPriority"}, id);
			auto& status = statuses[id];
			status.chance = read(row,"chance",0,100,100);
			auto& effect = status.effect;
			effect.turns = read(row,"turns",1,99,1);
			effect.damagePerTurn = read(row,"damagePerTurn",0,10000);
			effect.movePenalty = read(row,"movePenalty",0,100);
			effect.skip = row.value("skip",false);
			effect.silence = row.value("silence",false);
			effect.immobilize = row.value("immobilize",false);
			effect.maxStacks = read(row,"maxStacks",1,9,1);
			effect.removable = row.value("removable",true);
			effect.removalPriority = read(row,"removalPriority",0,100);
			bool hostile = effect.damagePerTurn || effect.movePenalty || effect.skip || effect.silence || effect.immobilize;
			const auto loadModifiers = [&](const char* field, bool relative) {
				if (!row.contains(field)) return;
				const auto& stats = row.at(field);
				const auto path = id + "." + field;
				if (!stats.is_object() || stats.empty()) fail(path + " must contain stat modifiers");
				for (const auto& [name, value] : stats.items())
				{
					const auto it = std::find(battleStatKeys.begin(),battleStatKeys.end(),name);
					if (it == battleStatKeys.end()) fail(path + " unknown stat " + name);
					const auto key = static_cast<BattleStat>(it - battleStatKeys.begin());
					if (relative && key >= BattleStat::Accuracy) fail(path + "." + name + " requires flat points");
					const int limit = relative || key >= BattleStat::Accuracy ? 100 : 10000;
					const int amount = read(stats,name.c_str(),-limit,limit);
					if (!amount) fail(path + "." + name + " cannot be zero");
					auto& change = effect.modifiers[key];
					(relative ? change.percent : change.flat) = amount;
					if (amount > 0) effect.beneficial = true;
					else hostile = true;
				}
			};
			loadModifiers("flat",false);
			loadModifiers("percent",true);
			if (hostile && effect.beneficial) fail(id + " cannot mix buffs and hostile effects");
			if (effect.beneficial && status.chance != 100) fail(id + " buffs always succeed");
			if (!hostile && !effect.beneficial) fail("empty status " + id);
			if (effect.maxStacks > 1 && effect.modifiers.empty()) fail(id + " stacking requires stat modifiers");
		}
		if (root.contains("characters"))
		{
			if (!root.at("characters").is_object()) fail("characters must be an object");
			for (const auto& [actor, row] : root.at("characters").items())
				readStatusModifiers(statusProfiles[actor],row,"characters." + actor);
		}
		for (const auto& [id, trait] : traits.definitions)
			if (!trait.status.empty() && !statuses.contains(trait.status)) fail("unknown status for trait " + id);
		validateStatusSkills(*this);
	}
	catch (const std::exception& e) { fail(file.generic_string() + ": " + e.what()); }
}

std::shared_ptr<const BattleRules> loadBattleRules(const std::filesystem::path& directory, bool training)
{
	const auto file = directory / "battle_rules.json";
	if (!std::filesystem::exists(file)) return {};
	try
	{
		std::ifstream input(file);
		if (!input) fail("cannot open file");
		const auto root = Json::parse(input);
		if (!root.is_object() || !read(root, "version", 1, 2)) fail("unsupported version");
		if (!root.value(training ? "training" : "campaign", false)) return {};
		if (root.at("version") == 2)
			fields(root, {"version","training","campaign","scaling","evasion","critical","statusResistance",
				"damage","characters","skills","campaignRolls"}, "rules");
		else fields(root, {"version","training","campaign","scaling","hit","critical","damage",
			"characters","skills","campaignRolls"}, "rules");
		auto r = std::make_shared<BattleRules>(root.at("version") == 2);
		r->rolls = training || root.value("campaignRolls", true);
		const auto& s = root.at("scaling");
		if (r->revised)
			fields(s, {"attackPerStr","hpPerVit","magicPerInt","mpPerWil","agilityPerMove","moveCap","heartPerPoint"}, "scaling");
		else fields(s, {"attackPerStr","hpPerVit","endPerDefense","magicPerInt","mpPerWil","wilPerResistance"}, "scaling");
		r->attackPerStr = read(s, "attackPerStr", 0, 1000, r->attackPerStr);
		r->hpPerVit = read(s, "hpPerVit", 0, 1000, r->hpPerVit);
		r->endPerDefense = read(s, "endPerDefense", 1, 1000, r->endPerDefense);
		r->magicPerInt = read(s, "magicPerInt", 0, 1000, r->magicPerInt);
		r->mpPerWil = read(s, "mpPerWil", 0, 1000, r->mpPerWil);
		r->wilPerResistance = read(s, "wilPerResistance", 1, 1000, r->wilPerResistance);
		const auto& c = root.at("critical");
		if (r->revised)
		{
			r->agilityPerMove = read(s, "agilityPerMove", 1, 1000, 10);
			r->moveCap = read(s, "moveCap", 0, 100, 5);
			r->heartPerPoint = read(s, "heartPerPoint", 0, 1000, 2);
			const auto rate = [&](const char* name, BattleRules::Rate& out) {
				const auto& row = root.at(name);
				if (&out == &r->criticalRate)
					fields(row, {"base","perPointBp","statMax","max","damagePercent","maxDamagePercent"},name);
				else fields(row, {"base","perPointBp","statMax","max"},name);
				out.base = read(row,"base",0,100,out.base);
				out.perPointBp = read(row,"perPointBp",0,10000,out.perPointBp);
				out.statMax = read(row,"statMax",0,100,out.statMax);
				out.finalMax = read(row,"max",0,100,out.finalMax);
				if (out.statMax > out.finalMax) fail(std::string(name) + ".statMax exceeds max");
			};
			rate("evasion",r->evasionRate);
			rate("critical",r->criticalRate);
			rate("statusResistance",r->statusRate);
			r->criticalDamageCap = read(c,"maxDamagePercent",100,1000,200);
		}
		else
		{
			const auto& h = root.at("hit");
			fields(h, {"base", "agility", "min", "max", "side", "rear"}, "hit");
			fields(c, {"base", "min", "max", "side", "rear", "damagePercent"}, "critical");
			chance(h, r->hit, "hit");
			chance(c, r->critical, "critical");
			r->agility = read(h, "agility", 0, 100, r->agility);
		}
		r->criticalPercent = read(c, "damagePercent", 100, 1000, r->criticalPercent);
		if (r->revised && r->criticalPercent > r->criticalDamageCap) fail("critical damage exceeds cap");
		const auto& damage = root.at("damage");
		fields(damage, {"minimum", "guardPercent"}, "damage");
		r->minimum = read(damage, "minimum", 1, INT32_MAX, r->minimum);
		r->guardPercent = read(damage, "guardPercent", 1, 100, r->guardPercent);
		const auto& profiles = root.at("characters");
		const auto& skills = root.at("skills");
		if (!profiles.is_object() || !skills.is_object()) fail("characters and skills must be objects");
		for (const auto& [id, row] : profiles.items())
		{
			if (id.empty()) fail("empty character ID");
			r->characters.emplace(id, parseProfile(row, "characters." + id));
		}
		for (const auto& [id, row] : skills.items())
		{
			const auto* def = findSkillDefinition(id);
			if (!def) fail("unknown skill " + id);
			auto entry = r->skill(*def);
			if (def->effect == SkillEffect::Heal)
			{
				if (r->revised)
				{
					fields(row, {"power","healPerMagic"}, "skills." + id);
					entry.healPerMagic = read(row, "healPerMagic", 0, 1000, 1);
				}
				else
				{
					fields(row, {"power","healPerWil"}, "skills." + id);
					entry.healPerWil = read(row, "healPerWil", 0, 1000);
				}
			}
			else if (def->effect == SkillEffect::Strike || def->effect == SkillEffect::Spell)
			{
				fields(row, {"power", "heartScale", "alwaysHit", "canCrit", "accuracy", "critical"}, "skills." + id);
				entry.alwaysHit = row.value("alwaysHit", entry.alwaysHit);
				entry.canCrit = row.value("canCrit", entry.canCrit);
				entry.accuracy = read(row, "accuracy", -100, 100);
				entry.critical = read(row, "critical", -100, 100);
				if (r->revised && row.contains("heartScale")) fail("use scaling.heartPerPoint for " + id);
				entry.heartScale = read(row, "heartScale", 0, 1000, entry.heartScale);
			}
			else if (r->revised && def->effect == SkillEffect::Shield)
			{
				fields(row, {"power","shieldMagicPercent","shieldTurns"}, "skills." + id);
				entry.shieldMagicPercent = read(row, "shieldMagicPercent", 0, 500, 0);
				entry.shieldTurns = read(row, "shieldTurns", 0, 99, 0);
			}
			else if (r->revised && !def->statusTag.empty())
			{
				fields(row, {"kind"}, "skills." + id);
				const auto kind = row.at("kind").get<std::string>();
				if (kind != "physical" && kind != "magic") fail("invalid status kind for " + id);
				entry.physicalStatus = kind == "physical";
			}
			else fail("unsupported damage rule for " + id);
			entry.power = read(row, "power", 0, INT32_MAX, entry.power);
			r->skills.emplace(id, entry);
		}
		r->traits = BattleTraits::load(directory, training);
		r->traits.percentRecovery = r->revised;
		r->elements = BattleElements::load(directory, training, r->traits);
		r->loadStatuses(directory / "status_effects.json", training);
		return r;
	}
	catch (const std::exception& e) { fail(file.generic_string() + ": " + e.what()); }
}

const BattleRules::Profile& BattleRules::profile(const std::string& actor) const
{
	static const Profile empty;
	const auto it = characters.find(actor);
	return it == characters.end() ? empty : it->second;
}

BattleRules::Skill BattleRules::skill(const SkillDefinition& def) const
{
	if (const auto it = skills.find(def.id); it != skills.end())
	{
		// The rules may override base power, especially for healing.
		auto result = it->second;
		result.power += std::min(INT32_MAX - result.power, def.powerBonus);
		return result;
	}
	const bool physical = def.effect == SkillEffect::Strike;
	return { !physical, physical, 0, 0, def.power, def.usesHeart ? (revised ? heartPerPoint : 1) : 0,
		0, revised && def.effect == SkillEffect::Heal ? 1 : 0, physical };
}

int BattleRules::Skill::shieldPower(const BattleUnit& caster) const
{
	const auto flat = power + std::int64_t(caster.attributes.heart) * heartScale;
	const auto magic = std::int64_t(caster.stat(BattleStat::Magic)) * shieldMagicPercent;
	return static_cast<int>(std::clamp<std::int64_t>((flat * 100 + magic + 50) / 100, 0, INT32_MAX));
}

std::int64_t BattleRules::Skill::healingPower(const BattleUnit& caster) const
{
	return power + std::int64_t(caster.stat(BattleStat::Magic)) * healPerMagic
		+ std::int64_t(caster.attributes.willpower) * healPerWil + std::int64_t(caster.attributes.heart) * heartScale;
}

int BattleRules::Rate::basisPoints(std::int64_t points, std::int64_t bonuses) const
{
	const auto natural = std::clamp<std::int64_t>(base * 100 + points * perPointBp, 0, statMax * 100);
	return static_cast<int>(std::clamp<std::int64_t>(natural + bonuses * 100, 0, finalMax * 100));
}

int BattleRules::movementBonus(int invested) const
{
	return revised ? std::min(moveCap, invested / agilityPerMove) : 0;
}

CombatAttributes BattleRules::contributions(const std::string& actor, CombatAttributes a) const
{
	// Version 2 base values already include the profile's initial attributes.
	const auto& start = profile(actor).attributes;
	if (revised && start)
	{
		a.strength -= start->strength;
		a.vitality -= start->vitality;
		a.endurance -= start->endurance;
		a.intelligence -= start->intelligence;
		a.ward -= start->ward;
		a.willpower -= start->willpower;
	}
	return a;
}

int BattleRules::Component::total() const
{
	return static_cast<int>(std::clamp<std::int64_t>(base + std::int64_t(input) * scale / divisor, 0, INT32_MAX));
}

std::array<BattleRules::Component, 4> BattleRules::components(const BattleStats& base, const CombatAttributes& a) const
{
	return {{
		{"attack", "str", base.attack, a.strength, attackPerStr, 1},
		{"defense", "end", base.defense, a.endurance, 1, endPerDefense},
		{"magic", "int", base.magic, a.intelligence, magicPerInt, 1},
		{"resistance", revised ? "ward" : "wil", base.resistance, revised ? a.ward : a.willpower, 1, revised ? 1 : wilPerResistance}
	}};
}

BattleStats BattleRules::derive(const BattleStats& base, const CombatAttributes& a) const
{
	const auto add = [](int initial, int value, int scale = 1) {
		return static_cast<int>(std::clamp<std::int64_t>(initial + std::int64_t(value) * scale, 0, INT32_MAX));
	};
	BattleStats result = base;
	result.maxHp = std::max(1, add(base.maxHp, a.vitality, hpPerVit));
	result.move = add(base.move, movementBonus(a.investedAgility));
	result.maxMp = add(base.maxMp, a.willpower, mpPerWil);
	const auto [attack, defense, magic, resistance] = components(base, a);
	result.attack = attack.total();
	result.defense = defense.total();
	result.magic = magic.total();
	result.resistance = resistance.total();
	result.agility = a.agility;
	return result;
}

void BattleRules::apply(BattleUnit& unit) const
{
	unit.element = elements.actorElement(unit.actorDefinitionId);
	if (const auto it = statusProfiles.find(unit.actorDefinitionId); it != statusProfiles.end())
		unit.statusModifiers = it->second;
	const auto& p = profile(unit.actorDefinitionId);
	if (!p.base) return;
	auto base = *p.base;
	base.move = unit.base.move;
	base.jump = unit.base.jump;
	base.basicAttack = unit.base.basicAttack;
	unit.base = derive(base, contributions(unit.actorDefinitionId,unit.attributes));
	unit.hp = std::min(unit.hp, unit.base.maxHp);
	unit.mp = std::min(unit.mp, unit.base.maxMp);
}

BattleUnit partyBattleUnit(const PartyMember& member, const std::set<std::string>& flags)
{
	BattleUnit unit;
	unit.team = Team::Player;
	unit.actorDefinitionId = member.id;
	unit.growth = member.growth;
	unit.classId = member.classId;
	unit.base = battleStatsFor(Team::Player, member.id);
	unit.attributes = BattleSession::profileFrom(member).attributes;
	unit.base.maxHp = member.maxHp;
	unit.base.maxMp = member.maxMp;
	unit.hp = member.hp;
	unit.mp = member.mp;
	unit.mpRegen = member.mpRegen;
	if (const auto rules = battleTactics().rules)
	{
		rules->apply(unit);
		rules->traits.equip(unit,flags);
	}
	applyEquipment(unit.base, member.gear);
	return unit;
}

int FieldHeal::amount(const std::vector<PartyMember>& party, const std::set<std::string>& flags) const
{
	if (caster >= party.size() || target >= party.size()) return 0;
	const auto& from = party[caster];
	const auto& to = party[target];
	if (!from.profile || !to.profile || from.hp <= 0 || to.hp <= 0 || to.hp >= to.maxHp) return 0;
	if (std::find(from.skills.begin(), from.skills.end(), skill) == from.skills.end()) return 0;
	const auto* def = actorSkill(from.id, skill, from.growth);
	if (!def || def->effect != SkillEffect::Heal || from.mp < def->cost) return 0;
	auto healer = partyBattleUnit(from,flags);
	healer.id = static_cast<BattleUnitId>(caster + 1);
	auto ally = caster == target ? healer : partyBattleUnit(to,flags);
	ally.id = static_cast<BattleUnitId>(target + 1);
	return std::min(to.maxHp - to.hp, BattleResolver::healing(battleTactics(),healer,ally,*def));
}

bool FieldHeal::apply(std::vector<PartyMember>& party, const std::set<std::string>& flags) const
{
	const int hp = amount(party,flags);
	if (hp <= 0) return false;
	auto& from = party[caster];
	from.mp -= actorSkill(from.id, skill, from.growth)->cost;
	party[target].hp += hp;
	return true;
}

void refreshPartyLimits(PartyMember& member)
{
	const auto rules = battleTactics().rules;
	if (!rules || !member.profile) return;
	const auto& p = rules->profile(member.id);
	if (!p.base) return;
	const auto stats = rules->derive(*p.base, rules->contributions(member.id,BattleSession::profileFrom(member).attributes));
	member.maxHp = stats.maxHp;
	member.maxMp = stats.maxMp;
	member.hp = std::min(member.hp, member.maxHp);
	member.mp = std::min(member.mp, member.maxMp);
}
}
