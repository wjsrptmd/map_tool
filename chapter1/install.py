"""Install the sample over the local resource pack. Does not touch any save files."""
import sys
sys.dont_write_bytecode = True
import json
from pathlib import Path

from scenario import cast, ids, events, battles, strings, text, tests, scenes
from world import HOME, FOREST, WIND, names, layout

root = Path(__file__).resolve().parents[1]
res = root / 'resources'

chapter = 'maps/world/chapter1/'
outputs = {}


def read(path):
    return json.loads((res / path).read_text(encoding='utf-8-sig'))


def write(path, data):
    outputs[path] = data if isinstance(data, str) else json.dumps(data, ensure_ascii=False, indent=2) + '\n'


def character(key, hp, mp, stats, skills):
    return dict(id=ids[key], classId='unpromoted', stats=dict(zip(['str','agi','vit','end','int','wil'], stats)),
                resources=dict(hp=dict(current=hp, max=hp), mp=dict(current=mp, max=mp, regenPerTurn=3)), skills=skills)


def setup():
    config = read('config/game_config.json')
    config['startMap'] = dict(chapter=1, x=HOME[0], y=HOME[1])
    config['character']['id'] = ids['D']
    config['cameraZoom'] = 1.3
    write('config/game_config.json', config)
    write('config/save_config.json', dict(gameId=102, slots=3))
    hero = character('D', 40, 12, (6, 10, 9, 8, 10, 9), ['meteor', 'stardust'])
    write('config/start_member.json', dict(members=[hero]))
    companions = [character('N', 42, 12, (8, 13, 8, 9, 10, 11), ['touch', 'rally'])]
    write(chapter + 'story.json', dict(version=1, explicitExits=True, events=events, battles=battles,
                                        scenes=scenes, companions=dict(members=companions)))
    write(chapter + 'story_test.json', tests)
    write(chapter + 'character_placements.json', dict(playerStart=dict(position=dict(x=8, y=11), direction='right'), maps=[]))
    objects = read(chapter + 'object_placements.json')
    new_maps = (HOME, FOREST, WIND)
    objects['maps'] = [m for m in objects['maps'] if (m['map']['x'], m['map']['y']) not in new_maps]
    for place in new_maps:
        tiles, props = layout(place)
        write(chapter + f'{place[1]}_{place[0]}.map', tiles)
        objects['maps'].append(props)
    write(chapter + 'object_placements.json', objects)
    for (x, y), pair in names.items():
        strings[f'map.1.{y}_{x}'] = pair


def actors():
    catalog = read('characters/character_info.json')
    by_id = {c['id']: c for c in catalog['characters']}
    for key, (_, donor, ko, en) in cast.items():
        ident = ids[key]
        source = f'{donor:08}'
        strings[f'character.{ident}.name'] = (ko, en)
        # Keep real definitions if the temporary sprite has since been replaced.
        if ident in by_id:
            if by_id[ident]['name'] != ko:
                raise ValueError('Character ID already in use: ' + ident)
            continue
        body = read(f'characters/{source}/character.json')
        body.update(id=ident, name=ko)
        for attr in ('move', 'aggro', 'isEnemy', 'respawnOnMapReentry'):
            body.pop(attr, None)
        animations = body['animations']
        for poses in animations.values():
            for direction in poses.values():
                direction['image'] = f"../{source}/" + direction['image']
        animations.setdefault('battle_idle', animations['idle'])
        write(f'characters/{ident}/character.json', body)
        catalog['characters'].append(dict(id=ident, name=ko, definition=f'{ident}/character.json'))
    for c in catalog['characters']:
        strings.setdefault("character." + c['id'] + ".name", (c['name'], c['name']))
    write('characters/character_info.json', catalog)


def combat():
    data = read('config/combat.json')
    skills = data['skills']
    skills['fireball']['canAttackAfterMove'] = False
    for key, effect, cost, reach, power, name, description in [
        ('basic_melee', 'strike', 0, 1, 0, '기본 공격|Attack', '인접한 적을 공격한다.|Hit an adjacent enemy.'),
        ('basic_bow', 'strike', 0, 3, 0, '원거리 공격|Ranged attack', '이동 전에 세 칸까지 공격한다.|Attack up to three tiles before moving.'),
        ('silver_stroke', 'spell', 0, 3, 1, '은빛 한 획|Silver Stroke', '은빛 선을 뻗어 마법 피해를 준다.|Draw a silver line to deal magic damage.'),
        ('touch', 'heal', 3, 3, 16, '치유의 손길|Healing Touch', '아군 한 명의 HP를 {power} 회복한다.|Restore {power} HP to one ally.'),
        ('rally', 'empower', 3, 4, 10, '힘찬 응원|Rally', '아군의 다음 공격 피해가 {power} 증가한다.|Increase an ally’s next hit by {power}.'),
        ('meteor', 'spell', 3, 4, 8, '별똥별|Shooting Star', '별을 떨어뜨려 적 하나에게 마법 피해를 준다.|Call down a star on one enemy.'),
        ('stardust', 'expose', 2, 4, 9, '별가루|Stardust', '적이 다음 한 번 받는 피해가 {power} 증가한다.|Increase the next hit by {power}.'),
    ]:
        skills[key] = dict(effect=effect, cost=cost, range=reach, power=power, canAttackAfterMove=key != 'basic_bow')
        text(f'skill.{key}.name', name)
        text(f'skill.{key}.description', description)
    skills['meteor']['primary'] = skills['silver_stroke']['primary'] = 'intelligence'
    for key, name in [('power_strike', '강타|Power Strike'), ('fireball', '화염구|Fireball'), ('cover', '엄호|Cover')]:
        text(f'skill.{key}.name', name)
    overrides = dict(D=dict(basicAttack='silver_stroke', attack=6, defense=3, magic=2),
                     N=dict(attack=9, defense=4, move=5),
                     W=dict(maxHp=18, attack=6, move=4),
                     A=dict(maxHp=34, attack=9, defense=3, move=4))
    data['characters'].update({ids[k]: v for k, v in overrides.items()})
    data['characters']['00000006'] = dict(basicAttack='basic_bow')
    write('config/combat.json', data)


def localize():
    style = read('ui/field_ui.json')
    style['hud']['showLocation'] = True
    write('ui/field_ui.json', style)
    text('battle.hud.tooltip.coverTitle', '엄호|Cover')
    for item, english in zip(read('ui/samples/field_preview.json')['items'],
                             ['Healing herb', 'Spring water', 'Bread', 'Forest berry', 'Cloak', 'Boots', 'Pass', 'Letter']):
        strings["item." + item['id'] + ".name"] = (item['name'], english)
    text('game.windowTitle', '제1장 · 별을 주우러 가자!|Chapter 1 · Let’s Catch a Star!')
    text('class.unpromoted.name', '미전직|Unclassed')
    text('story.retry', '전투에서 패했다. 전투 전 상태로 돌아왔다. 표식을 다시 선택하면 재도전할 수 있다.|Defeat. Your party has been restored. Select the marker to retry.')
    text('story.current', '지금 할 일|Current objective')
    for key, name, desc in [
        ('sketch', '나루의 지도|Naru’s map', '차 얼룩 옆에 산길이 그려져 있다. 여백은 마법 관찰 기록용이다.|A tea-stained trail map with room for spell notes.'),
        ('intro', '스승의 소개장|Letter of introduction', '왕도 마법학회의 등잔 제작자에게 전하자.|Deliver to the lamp maker at the capital’s Magic Society.'),
    ]:
        text(f'item.{key}.name', name)
        text(f'item.{key}.description', desc)
    # The earlier local bundle used Korean literals in its UI files. Bind them to its existing keys.
    menus = {'field_menu': 'menu', 'save_load': 'saveLoad', 'ui_config': 'common',
             'inventory': 'inventory', 'status': 'status', 'equipment': 'equipment', 'journal': 'journal', 'settings': 'settings'}
    catalogs = [read('locales/' + code + '.json') for code in ('ko', 'en')]
    for filename, page in menus.items():
        path = f'ui/{filename}.json'
        doc = read(path)
        prefix = 'ui.' + page + '.'
        if filename in ('field_menu', 'status'):
            doc['title'] = prefix + 'title'
        for block in ('items', 'tabs', 'stats', 'aliases', 'gauges'):
            for row in doc.get(block, []):
                row['label'] = prefix + ('' if block == 'items' else block + '.') + row['id']
        for block in ('labels', 'primary', 'classes', 'effectKinds'):
            for k, original in doc.get(block, {}).items():
                key = prefix + ('' if page == 'common' else block + '.') + k
                for num, catalog in enumerate(catalogs):
                    value = doc.get('translations', {}).get('en', {}).get(k, original) if num else original
                    catalog['strings'].setdefault(key, value)
                doc[block][k] = key
        if page == 'settings':
            doc['shade']['label'] = prefix + 'shade.label'
            for row in doc['shade']['choices']:
                row['label'] = prefix + 'shade.' + row['id']
        if page == 'common':
            doc['preview']['enabled'] = False
            for k in doc['input']['keyLabels']:
                doc['input']['keyLabels'][k] = 'ui.keys.' + k
        write(path, doc)
    for num, code in enumerate(('ko', 'en')):
        catalog = catalogs[num]
        for key, pair in strings.items():
            if num and key.startswith('character.000000') and key in catalog['strings']:
                continue
            catalog['strings'][key] = pair[num]
        for k in ('power_strike', 'cover', 'fireball'):
            catalog['strings'][f'skill.{k}.description'] = catalog['strings']['ui.status.effects.' + k]
        write('locales/' + code + '.json', catalog)


if __name__ == '__main__':
    setup()
    actors()
    combat()
    localize()
    for relative, contents in outputs.items():
        dest = res / relative
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(contents.encode('utf-8'))
    print(f'Installed {len(events)} events, {len(battles)} battles, {len(names)} maps.')
