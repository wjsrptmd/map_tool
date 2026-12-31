#include "BattleTraits.hpp"
#include "../model/MapFile.hpp"
#include "BattleSkills.hpp"
#include "../util/Log.hpp"
#include <algorithm>
#include <fstream>

namespace maptool
{
namespace
{
using Json = nlohmann::json;

void keys(const Json& row, std::initializer_list<std::string_view> known, const std::string& at)
{
	if (!row.is_object()) fail(at + " must be an object");
	for (const auto& [key, value] : row.items())
		if (std::find(known.begin(), known.end(), key) == known.end()) fail(at + "." + key + " is unknown");
}

int number(const Json& row, const char* key, int low, int high, int fallback = 0)
{
	if (!row.contains(key)) return fallback;
	const auto& n = row.at(key);
	if (!n.is_number_integer() || n < low || n > high) fail(std::string(key) + " out of range");
	return n.get<int>();
}

TraitDefinition parseTrait(const Json& row)
{
	keys(row, {"trigger","when","effect","group","priority","uses","reset","hidden"}, "definition");
	TraitDefinition d;
	const auto trigger = row.at("trigger").get<std::string>();
	const auto& effect = row.at("effect");
	const auto when = row.value("when", Json::object());
	if (trigger == "attack")
	{
		d.trigger = TraitTrigger::Attack;
		keys(effect, {"power","damagePercent","accuracy","critical"}, "effect");
		d.power = number(effect,"power",-10000,10000);
		d.damagePercent = number(effect,"damagePercent",0,500);
		d.accuracy = number(effect,"accuracy",-100,100);
		d.critical = number(effect,"critical",-100,100);
		if (!d.power && !d.damagePercent && !d.accuracy && !d.critical) fail("empty attack modifier");
		keys(when, {"skill","ownerHpMax","targetHpMax","moved","kind","rear","flank","highGround","dash","usesHeart"}, "when");
		if (when.contains("usesHeart")) d.usesHeart = when.at("usesHeart").get<bool>();
		d.kind = when.value("kind", "");
		if (!d.kind.empty() && d.kind != "physical" && d.kind != "magic") fail("invalid damage kind");
		if (when.contains("rear")) d.rear = when.at("rear").get<bool>();
		if (when.contains("flank")) d.flank = when.at("flank").get<bool>();
		if (when.contains("highGround")) d.highGround = when.at("highGround").get<bool>();
		if (when.contains("dash")) d.dash = when.at("dash").get<bool>();
	}
	else if (trigger == "heal")
	{
		d.trigger = TraitTrigger::Heal;
		keys(effect, {"healing"}, "effect");
		d.healing = number(effect,"healing",-10000,10000);
		if (!d.healing) fail("empty healing modifier");
		keys(when, {"skill","ownerHpMax","targetHpMax","moved"}, "when");
	}
	else if (trigger == "element")
	{
		keys(when, {"element"}, "when");
		keys(effect, {"dealtPercent", "receivedPercent"}, "effect");
		if (row.contains("uses") || row.contains("group") || row.contains("priority"))
			fail("passive effects cannot have uses, groups or priority");
		d.trigger = TraitTrigger::Element;
		d.element = when.at("element").get<std::string>();
		d.dealtPercent = number(effect,"dealtPercent",-100,500);
		d.receivedPercent = number(effect,"receivedPercent",-100,500);
		if (d.element.empty() || (!d.dealtPercent && !d.receivedPercent)) fail("empty element effect");
	}
	else if (trigger == "turnStart" || trigger == "movement" || trigger == "battleStart" || trigger == "passive")
	{
		keys(when, {}, "when");
		if (row.contains("uses") || row.contains("group") || row.contains("priority"))
			fail("passive effects cannot have uses, groups or priority");
		if (trigger == "passive")
		{
			d.trigger = TraitTrigger::Passive;
			keys(effect, {"basicRange","magic","evasion","criticalDamage"}, "effect");
			d.basicRange = number(effect,"basicRange",0,100);
			d.magic = number(effect,"magic",0,10000);
			d.evasion = number(effect,"evasion",0,100);
			d.criticalDamage = number(effect,"criticalDamage",0,100);
			if (!d.basicRange && !d.magic && !d.evasion && !d.criticalDamage) fail("empty passive effect");
		}
		else if (trigger == "battleStart")
		{
			d.trigger = TraitTrigger::BattleStart;
			keys(effect, {"animation"}, "effect");
			d.entryAnimation = effect.at("animation").get<std::string>();
			if (d.entryAnimation.empty()) fail("empty battle start animation");
		}
		else if (trigger == "turnStart")
		{
			d.trigger = TraitTrigger::TurnStart;
			keys(effect, {"hpPercent","mpPercent","mpBoost"}, "effect");
			d.hpPercent = number(effect,"hpPercent",0,100);
			d.mpPercent = number(effect,"mpPercent",0,100);
			d.mpBoost = number(effect,"mpBoost",0,1000);
			if (!d.hpPercent && !d.mpPercent && !d.mpBoost) fail("empty recovery");
		}
		else
		{
			d.trigger = TraitTrigger::Movement;
			keys(effect, {"terrainDiscount","move"}, "effect");
			d.move = number(effect,"move",0,100);
			d.terrainDiscount = number(effect,"terrainDiscount",1,100);
			if (!d.terrainDiscount && !d.move) fail("empty movement effect");
		}
	}
	else if (trigger == "lethal")
	{
		d.trigger = TraitTrigger::Lethal;
		keys(effect, {"survive"}, "effect");
		if (!effect.value("survive",false)) fail("expected survive");
		keys(when, {"ownerHpMax"}, "when");
	}
	else if (trigger == "statusModifier")
	{
		d.trigger = TraitTrigger::StatusModifier;
		keys(when, {"status"}, "when");
		keys(effect, {"accuracy","resistance"}, "effect");
		if (row.contains("uses") || row.contains("group") || row.contains("priority"))
			fail("passive effects cannot have uses, groups or priority");
		d.status = when.value("status","");
		d.statusAccuracy = number(effect,"accuracy",-100,100);
		d.statusResistance = number(effect,"resistance",-100,100);
		if (!d.statusAccuracy && !d.statusResistance) fail("empty status modifier");
	}
	else if (trigger == "status")
	{
		d.trigger = TraitTrigger::Status;
		keys(effect, {"block"}, "effect");
		if (!effect.value("block",false)) fail("expected block");
		keys(when, {"status","ownerHpMax","skill"}, "when");
		d.status = when.at("status").get<std::string>();
		if (d.status.empty()) fail("empty status tag");
	}
	else fail("unknown trigger " + trigger);

	if (when.contains("moved")) d.moved = when.at("moved").get<bool>();
	d.skill = when.value("skill", "");
	if (!d.skill.empty() && !findSkillDefinition(d.skill)) fail("unknown skill " + d.skill);
	d.ownerHpMax = number(when,"ownerHpMax",0,100,100);
	d.targetHpMax = number(when,"targetHpMax",0,100,100);
	d.hidden = row.value("hidden",false);
	d.group = row.value("group","");
	d.priority = number(row,"priority",-10000,10000);
	d.uses = number(row,"uses",1,10000);
	const auto reset = row.value("reset","battle");
	if ((reset != "battle" && reset != "round") || (!d.uses && row.contains("reset"))) fail("invalid reset");
	d.perRound = reset == "round";
	if (d.trigger == TraitTrigger::Lethal && !d.uses) fail("survive needs limited uses");
	return d;
}
}

BattleTraits BattleTraits::load(const std::filesystem::path& directory, bool training)
{
	const auto custom = profileDirectory(directory) / "traits.json";
	const auto file = std::filesystem::is_regular_file(custom) ? custom : directory / "traits.json";
	if (!std::filesystem::exists(file)) return {};
	try
	{
		std::ifstream input(file);
		if (!input) fail("cannot open file");
		const auto root = Json::parse(input);
		if (!root.value(training ? "training" : "campaign",false)) return {};
		return parse(root);
	}
	catch (const std::exception& e) { fail(file.generic_string() + ": " + e.what()); }
}

BattleTraits BattleTraits::parse(const Json& root)
{
	keys(root, {"version","training","campaign","definitions","characters","classes","races"}, "traits");
	if (number(root,"version",1,1) != 1) fail("unsupported trait version");
	BattleTraits t;
	t.enabled = true;
	const auto& defs = root.at("definitions");
	if (!defs.is_object()) fail("definitions must be an object");
	for (const auto& [id, row] : defs.items())
	{
		if (id.empty()) fail("empty trait ID");
		try
		{
			auto base = row;
			if (row.contains("levels")) base.erase("levels");
			t.definitions.emplace(id, parseTrait(base));
			if (!row.contains("levels")) continue;
			const auto& levels = row.at("levels");
			if (!levels.is_array() || levels.empty() || levels.size() > 4)
				fail("levels requires one to four upgrades");
			for (const auto& patch : levels)
			{
				keys(patch, {"effect","uses","when"}, "levels");
				if (patch.empty()) fail("empty upgrade");
				auto ranked = base;
				if (patch.contains("when"))
				{
					// Each rank starts from the base. Null drops one condition, keeping the other filters.
					if (!patch.at("when").is_object()) fail("level condition must be an object");
					ranked["when"].merge_patch(patch.at("when"));
				}
				if (patch.contains("effect")) ranked.at("effect").update(patch.at("effect"));
				if (patch.contains("uses")) ranked["uses"] = patch.at("uses");
				t.levels[id].push_back(parseTrait(ranked));
			}
		}
		catch (const std::exception& e) { fail("definitions." + id + ": " + e.what()); }
	}
	const auto reference = [&](const std::string& id) {
		if (!t.definitions.contains(id)) fail("unknown trait " + id);
		return id;
	};
	const auto actors = root.value("characters", Json::object());
	const auto races = root.value("races", Json::object());
	if (!races.is_object()) fail("races must map race IDs to traits");
	for (const auto& [race, grants] : races.items())
	{
		if (race.empty()) fail("empty race");
		auto& ids = t.races[race];
		if (grants.is_string()) ids.push_back(reference(grants));
		else
		{
			if (!grants.is_array() || grants.empty()) fail("races." + race + " needs one or more traits");
			for (const auto& id : grants) ids.push_back(reference(id));
		}
	}
	const auto jobs = root.value("classes", Json::object());
	if (!actors.is_object() || !jobs.is_object()) fail("characters and classes must be objects");
	for (const auto& [actor, row] : actors.items())
	{
		if (actor.empty()) fail("empty actor ID");
		keys(row, {"personal","retiredTraits","story","race","element","additionalClasses"}, "characters." + actor);
		auto& slot = t.characters[actor];
		slot.race = row.value("race", "");
		slot.element = row.value("element", "");
		slot.additionalClasses = row.value("additionalClasses", std::vector<std::string>{});
		if (!slot.race.empty() && !t.races.contains(slot.race)) fail("unknown race " + slot.race);
		for (const auto& job : slot.additionalClasses)
			if (job.empty() || !jobs.contains(job)) fail("unknown additional class " + job);
		if (row.contains("personal")) slot.personal = reference(row.at("personal"));
		const auto retired = row.value("retiredTraits", Json::object());
		if (!retired.is_object()) fail("retiredTraits must map trait IDs to past rank prices");
		for (const auto& [id, prices] : retired.items())
		{
			if (id.empty() || !prices.is_array() || prices.empty() || prices.size() > 4)
				fail("invalid retired trait " + id);
			for (const auto& price : prices)
			{
				if (!price.is_number_integer() || price < 1 || price > 10000) fail("invalid retired rank price");
				slot.retiredTraits[id].push_back(price.get<int>());
			}
		}
		const auto grants = row.value("story", Json::object());
		if (!grants.is_object()) fail("story must map flags to traits");
		for (const auto& [flag, id] : grants.items())
		{
			if (flag.empty()) fail("empty story flag");
			slot.story[flag] = reference(id);
		}
	}
	for (const auto& [job, id] : jobs.items())
	{
		if (job.empty()) fail("empty class ID");
		t.classes[job] = reference(id);
	}
	return t;
}

const TraitSlots& BattleTraits::slots(const std::string& actor) const
{
	static const TraitSlots empty;
	const auto it = characters.find(actor);
	return it == characters.end() ? empty : it->second;
}

const TraitDefinition& BattleTraits::atLevel(const std::string& id, int level) const
{
	if (level <= 1) return definitions.at(id);
	return levels.at(id).at(level - 2);
}

int TurnRecovery::amount() const
{
	// Keep fractions through the boost and round up only once.
	return static_cast<int>(std::min<std::int64_t>(INT32_MAX, (scaled() + 9999) / 10000));
}

TurnRecovery BattleTraits::recovery(const BattleUnit& unit, bool mp) const
{
	TurnRecovery r{ mp && !percentRecovery ? std::max(0, unit.mpRegen) : 0, mp ? unit.base.maxMp : unit.base.maxHp };
	for (const auto& slot : unit.traits)
	{
		const auto& d = definitionFor(slot);
		r.percent = std::min(100, r.percent + (mp ? d.mpPercent : d.hpPercent));
		if (mp) r.boost = std::min(10000, r.boost + d.mpBoost);
	}
	return r;
}

int BattleTraits::terrainDiscount(const BattleUnit& unit) const
{
	int discount = 0;
	for (const auto& slot : unit.traits)
		discount = std::max(discount, definitionFor(slot).terrainDiscount);
	return discount;
}

void BattleTraits::equip(BattleUnit& unit, const std::set<std::string>& flags, const Json* overrides) const
{
	unit.traits.clear();
	unit.traitMove = unit.rangeBonus = unit.magicBonus = unit.evasionBonus = unit.criticalDamageBonus = 0;
	unit.entryAnimation = "battle_enter";
	if (!enabled) return;
	TraitSlots slot;
	if (const auto p = characters.find(unit.actorDefinitionId); p != characters.end()) slot = p->second;
	if (overrides)
	{
		keys(*overrides, {"personal","additionalClasses"}, "traits");
		slot.additionalClasses = overrides->value("additionalClasses",slot.additionalClasses);
		for (const auto& job : slot.additionalClasses)
			if (!classes.contains(job)) fail("unknown additional class " + job);
		slot.personal = overrides->value("personal",slot.personal);
	}
	std::set<std::string> seen;
	bool hasEntry = false;
	const auto add = [&](const std::string& id, const char* source, const std::string& origin = "") {
		if (id.empty() || !seen.insert(id).second) return;
		const auto def = definitions.find(id);
		if (def == definitions.end()) fail("unknown trait " + id);
		if (def->second.trigger == TraitTrigger::BattleStart)
		{
			if (hasEntry && unit.entryAnimation != def->second.entryAnimation)
				fail("conflicting entry animations for " + unit.actorDefinitionId);
			unit.entryAnimation = def->second.entryAnimation;
			hasEntry = true;
		}
		unit.traits.push_back({id,source,0,origin,1 + unit.growth.spentRanks(true, id)});
		const auto& bonus = definitionFor(unit.traits.back());
		if (def->second.trigger == TraitTrigger::Movement) unit.traitMove += bonus.move;
		if (def->second.trigger == TraitTrigger::Passive)
		{
			unit.rangeBonus += bonus.basicRange;
			unit.magicBonus += bonus.magic;
			unit.evasionBonus += bonus.evasion;
			unit.criticalDamageBonus += bonus.criticalDamage;
		}
	};
	if (const auto i = races.find(slot.race); i != races.end())
		for (const auto& id : i->second) add(id,"race",slot.race);
	add(slot.personal,"personal");
	if (const auto i = classes.find(unit.classId); i != classes.end()) add(i->second,"class",unit.classId);
	for (const auto& job : slot.additionalClasses)
		if (job != unit.classId) add(classes.at(job),"class",job);
	for (const auto& [flag, id] : slot.story)
		if (flags.contains(flag)) add(id,"story");
}

TraitEffects BattleTraits::evaluate(TraitTrigger trigger, const BattleUnit& owner, const BattleUnit& target,
	const SkillDefinition& skill, bool rear, bool flank, bool highGround, bool dash) const
{
	TraitEffects result;
	if (owner.traits.empty()) return result;
	const auto above = [](const BattleUnit& u, int percent) {
		return std::int64_t(u.hp)*100 > std::int64_t(u.base.maxHp)*percent;
	};
	std::vector<const EquippedTrait*> eligible;
	for (const auto& slot : owner.traits)
	{
		const auto& t = definitionFor(slot);
		if (t.trigger != trigger || (t.uses && slot.used >= t.uses)) continue;
		if ((!t.skill.empty() && t.skill != skill.id) || (!t.status.empty() && t.status != skill.statusTag)
			|| (t.kind == "magic" && skill.effect != SkillEffect::Spell)
			|| (t.usesHeart && *t.usesHeart != skill.usesHeart)
			|| (t.kind == "physical" && skill.effect != SkillEffect::Strike)
			|| (t.moved && *t.moved != (owner.turnState == UnitTurnState::Moved))
			|| (t.rear && *t.rear != rear) || (t.flank && *t.flank != flank)
			|| (t.highGround && *t.highGround != highGround) || (t.dash && *t.dash != dash)
			|| above(owner,t.ownerHpMax) || above(target,t.targetHpMax)) continue;
		eligible.push_back(&slot);
	}
	std::sort(eligible.begin(),eligible.end(),[&](const auto* a, const auto* b) {
		const auto x = definitionFor(*a).priority, y = definitionFor(*b).priority;
		return x == y ? a->id < b->id : x > y;
	});
	std::set<std::string> groups;
	for (const auto* slot : eligible)
	{
		const auto& t = definitionFor(*slot);
		if (!t.group.empty() && !groups.insert(t.group).second) continue;
		result.ids.push_back(slot->id);
		result.power += t.power;
		result.damagePercent += t.damagePercent;
		result.accuracy += t.accuracy;
		result.critical += t.critical;
		result.healing += t.healing;
		// A single prevented death/status must never consume two independent saves.
		if (trigger == TraitTrigger::Lethal || trigger == TraitTrigger::Status) break;
	}
	return result;
}

void BattleTraits::commit(BattleUnit& unit, const std::set<std::string>& activated) const
{
	for (auto& slot : unit.traits)
		if (activated.contains(slot.id) && definitionFor(slot).uses) ++slot.used;
}

void BattleTraits::resetRound(BattleUnit& unit) const
{
	for (auto& slot : unit.traits)
		if (slot.used && definitionFor(slot).perRound) slot.used = 0;
}
}
