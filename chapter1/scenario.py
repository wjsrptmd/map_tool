"""Playable chapter one. Dialogue format: speaker|Korean|English."""
from world import HOME, FOREST, WIND

cast = {
    'D': (101, 1, '단비', 'Danbi'),
    'N': (121, 2, '나루', 'Naru'),
    'M': (122, 4, '스승', 'Master'),
    'W': (123, 5, '산늑대', 'Hill Wolf'),
    'A': (124, 6, '잿빛 우두머리', 'Ashfang'),
}
ids = {k: f"{v[0]:08}" for k, v in cast.items()}
events, battles, strings = [], {}, {}


def scene(place, when='', unless='', tint=(0, 0, 0, 0), actors=()):
    return dict(map=place, when=when, unless=unless, tint=tint,
                actors=[dict(actor=ids[k], at=[x, y], direction=d) for k, x, y, d in actors])


scenes = [
    scene(HOME, unless='pack', actors=[('N', 9, 10, 'down')]),
    scene(WIND, 'stone', 'spark', (20, 28, 84, 95)),
    scene(FOREST, 'descent', 'bridge', (60, 30, 55, 55)),
    scene(HOME, 'home', 'letter', (25, 19, 65, 90), actors=[('M', 26, 11, 'left')]),
    scene(HOME, 'letter', tint=(215, 145, 75, 40)),
]

def text(key, pair):
    ko, en = pair.split('|')
    strings[key] = (ko, en)
    return key


def dialogue(key, script):
    result = []
    for line in script.strip().splitlines():
        speaker, pair = line.strip().split('|', 1)
        row = dict(text=text(f"story.{key}.{len(result)}", pair))
        if ':' in speaker:
            speaker, condition = speaker.split(':')
            row['unless' if condition.startswith('!') else 'when'] = condition.lstrip('!')
        if speaker:
            row['speaker'] = f"character.{ids[speaker]}.name"
        result.append(row)
    return result


def event(key, place, at, label='', goal='', script='', *, actor='', after=None, to=None, **options):
    if after is None:
        after = [events[-1]['id']] if events else []
    row = dict(id=key, map=place, after=after, **options)
    if at is None:
        row['trigger'] = 'auto'
    else:
        row.update(at=at, label=text('place.' + key, label))
    if actor:
        row['actor'] = ids[actor]
    if goal:
        row['objective'] = text('goal.' + key, goal)
    if script:
        row['lines'] = dialogue(key, script)
    if to:
        row['to'] = dict(map=to[0], at=to[1])
    events.append(row)


def fight(key, arena, allies, enemies, victory):
    battles[key] = dict(arena=arena, allies=[ids[k] for k in allies], enemies=[ids[k] for k in enemies],
                        victory=dialogue(key + '_won', victory))


event('wish', HOME, None, goal='집 앞에서 나루의 지도를 펼쳐 보자.|Look at Naru’s map by the house.', script="""
|제1장　별을 주우러 가자!|Chapter 1   Let’s Catch a Star!
|어젯밤, 흰여우 마을의 지붕들이 한순간 파랗게 물들었다. 별 하나가 뒷산 너머로 떨어졌다.|Last night the roofs of White Fox Village turned blue for a heartbeat. A star fell beyond the ridge.
|흰여우는 타고난 마법 재능이 뛰어나다. 단비가 불꽃을 처음 피우던 나이에 나루는 벌써 친구들의 까진 무릎을 고쳐 주곤 했다.|White foxes have a natural gift for magic. By the time Danbi lit her first flame, Naru was already healing her friends’ scraped knees.
|이른 아침. 단비가 지팡이 끝에 콩알만 한 불꽃을 피워 찻물에 불을 댄다.|At dawn, Danbi lights the stove with a pea-sized flame from her staff.
N|단비야! 별똥별이 떨어진 자리에서 돌을 주우면 평생 마력이 마르지 않는대!|Danbi! Pick up a stone where a star fell and you’ll never run out of magic!
D|지난번엔 거기서 금이 자란다며.|Last time you said gold grew there.
N|그래서 네가 좀 봐 줬으면 해서. 마법이 깃든 돌은 알아볼 수 있지?|That’s why I need you. You can tell if a stone holds magic, right?
D|그런 돌이 진짜 있으면 스승님이 벌써 주워 오셨겠지.|If that stone were real, Master would’ve brought it home by now.
|단비가 찻물을 보온병에 붓고 잔을 두 개 챙겼다.|Danbi fills a flask and packs two cups.
N|어디 가?|Where are you going?
D|뒷산. 넌 안 가?|Up the hill. Aren’t you coming?
""")
event('pack', HOME, (9, 10), '나루의 지도|Naru’s map', '마을 동쪽 산길로 나가자.|Take the east trail.', """
N|지붕 위에서 봤어. 별이 저 소나무 뒤로 쏙 들어갔어.|I saw it from the roof. It went right behind that pine.
D|지도에 그린 이 동그라미는?|What’s this circle?
N|그건 찻잔 자국. 이쪽이 산이야.|A tea stain. The hill’s over here.
""", actor='N', join=ids['N'], item='sketch')
event('uphill', HOME, (34, 16), '뒷산으로|Climb the hill', '숲 한가운데 고목을 살펴보자.|Inspect the old tree in the woods.', to=(FOREST,(6,15)))
event('pine', FOREST, (17,8), '그을린 소나무|Scorched pine', '부러진 가지를 따라 동쪽 능선으로 가자.|Follow the snapped branches east.', """
D|여기엔 돌이 없는데.|No stone here.
N|잠깐. 나무 위를 봐. 꼭대기만 똑 잘렸어. 저쪽 나무도, 그다음 나무도!|Look up. The top’s gone. Same with that tree, and the next!
D|능선까지 튕겨 갔구나.|It skipped all the way to the ridge.
N|발자국 좀 봐. 늑대들도 다 그쪽으로 갔어.|Look at the tracks. The wolves went that way too.
""")
event('ridge', FOREST, (30,11), '능선으로|To the ridge', '움푹 팬 땅의 푸른빛을 조사하자.|Inspect the blue light in the hollow.', to=(WIND,(6,13)))
event('stone', WIND, (17,12), '푸른 돌|Blue stone', '바람을 피할 곳에서 불꽃 주문을 시험하자.|Try the flame spell out of the wind.', """
|검게 파인 땅 한가운데, 조약돌 하나가 푸른빛을 내고 있다.|A blue pebble glows in a hollow of scorched earth.
N|반씩 나눠 가질까?|Shall we split it?
D|넌 마력이 모자란 적도 없잖아.|You never run out of magic.
N|네가 절벽에서 굴렀던 날은? 밤새 치유 마법 쓰느라 내 꼬리 끝까지 저렸거든.|Remember when you fell off that cliff? I healed you all night. Even my tail went numb!
|단비의 손끝이 돌에 닿았다. 눈을 감아도 환했다. 다시 눈을 떴을 때 손에는 아무것도 없었다.|Danbi touches the stone. Light shines through her closed eyelids. When she opens them, her hand is empty.
D|……불꽃.|…Flame.
N|왜 그래?|What’s wrong?
D|아침에 차 끓일 때도 됐는데.|It worked when I made tea.
""")
event('spark', WIND, (11,12), '바람 막힌 바위 뒤|Behind the rock', '발소리가 들리는 서쪽 길로 가자.|Check the footsteps to the west.', """
|나루가 자기 꼬리로 바람을 막아 준다. 세 번을 더 외워도 불씨 하나 일지 않는다.|Naru shields the staff with her tail. Three tries later, still no spark.
D|나루. 평생 쓸 마력을 준댔어, 가져간댔어?|Naru. Did you say it gives you a lifetime of magic or takes it?
N|……내가 괜히 가자고 했지.|…I shouldn’t have dragged you here.
D|지팡이 먼저 챙긴 건 나야. 일단 내려가자.|I grabbed my staff first. Let’s head down.
|바위 너머로 발톱 긁는 소리가 난다.|Claws scrape against the rock.
""")
event('fall', WIND, (6,13), '산길의 늑대|Wolves on the trail', '서쪽 길로 숲에 내려가자.|Take the west trail down.', """
N|단비야, 뒤에!|Danbi, behind you!
D|파이어볼!|Fireball!
|작은 빛이 늑대의 머리 위로 힘없이 떠오른다.|A tiny light drifts over the wolf’s head.
N|……어디 가?|…Where’s it going?
|빛이 꼬리를 그리며 내리꽂힌다. 늑대 앞의 바위가 산산이 부서졌다.|The light streaks down and shatters the rock in front of the wolf.
N|너 방금 별을 떨어뜨렸어!|You just dropped a star!
D|……나는 파이어볼을 썼는데.|…I cast Fireball.
|기술에서 별똥별을 선택해 적 하나를 공격할 수 있다. 나루의 치유의 손길로 다친 아군의 HP를 회복할 수 있다.|Choose Shooting Star under Skills to hit one enemy. Use Naru’s Healing Touch to restore an ally’s HP.
""", battle='first_star', rest=True)
fight('first_star','plain_01','DN','WW',"""
N|불은 안 붙었네. 돌가루만 잔뜩이야.|Nothing caught fire. Just a lot of dust.
D|여기 네 지도에 좀 적어 줘. 파이어볼, 불꽃 없음. 위에서 떨어짐.|Write this on your map. Fireball. No fire. Falls from above.
N|이름은 별똥별. 발견자 나루!|Name, Shooting Star. Discovered by Naru!
D|시전자는 좀 크게 써.|Write the caster’s name bigger.
""")
event('descent', WIND, (6,13), '소나무 숲으로|Back to the pines', '옛 소나무 아래서 잠시 쉬자.|Rest beneath the old pine.', to=(FOREST,(30,11)))
event('tea', FOREST, (17,8), '남은 차를 나눈다|Share the tea', '산 아래 길목에서 늑대 무리를 막자.|Stop the pack at the foot of the hill.', """
|나루가 아침에 챙긴 차를 따른다. 아직 따뜻하다.|Naru pours the tea they packed. It’s still warm.
D|입학시험 첫 과제가 촛불 켜기야.|The first task on the entrance exam is lighting a candle.
N|……천장이 높아?|…How high’s the ceiling?
D|나루.|Naru.
N|미안. 나도 걱정돼서 그래.|Sorry. I’m worried too.
|산 아래서 길게 울음소리가 난다. 새끼 늑대 두 마리가 숲으로 달아난다.|A howl rises from below. Two wolf cubs flee into the woods.
N|아까 그 무리야. 큰 놈이 마을 쪽으로 내려가고 있어!|It’s the same pack. The big one’s heading for the village!
D|우리가 샛길로 가면 앞지를 수 있어. 안내해 줘.|We can cut them off. Show me the shortcut.
""", rest=True)
event('bridge', FOREST, (6,15), '마을 어귀를 지킨다|Guard the village path', '마을로 돌아가 스승님을 찾아가자.|Return to the village and find Master.', """
N|맨 뒤의 큰 놈 보여? 내가 네 주문에 힘을 보탤게.|See the big one in back? I’ll give your spell a boost.
D|잠깐. 저 녀석 털에 붙은 별가루가 보여. 거길 노려 볼게.|Wait. There’s stardust on its fur. I’ll aim there.
|단비의 별가루는 적이 다음 한 번 받는 피해를 늘린다. 나루의 힘찬 응원으로 단비의 다음 공격을 강화해 보자.|Stardust increases the next hit on one enemy. Use Naru’s Rally to boost Danbi’s next attack.
""", battle='pack_guard', rest=True)
fight('pack_guard','forest_01','DN','WWA',"""
|늑대들이 숲으로 물러난다. 나루가 지도 귀퉁이에 별을 하나 더 그린다.|The wolves retreat. Naru draws another star in the margin.
N|별가루. 발견자 단비. 이 정도면 커?|Stardust. Discovered by Danbi. Big enough?
D|……마을을 가렸잖아.|…You covered the village.
""")
event('home', FOREST, (6,15), '흰여우 마을로|To White Fox Village', '돌다리 건너 스승님께 지도를 보여 드리자.|Show Master the map across the bridge.', to=(HOME,(8,11)))
event('letter', HOME, (26,11), '스승의 집|Master’s house', '아침에 집 앞으로 와 있는 나루를 만나자.|Meet Naru outside your house in the morning.', """
|스승은 두 사람이 빼곡히 적은 지도를 읽고, 단비의 손 위에 심지 없는 등잔을 올려놓았다.|Master reads the crowded map and sets a lamp with no wick on Danbi’s palm.
|등잔은 금세 푸른빛으로 가득 찼다. 불꽃 없이도 작은 별들이 유리 안을 맴돌았다.|Blue light fills the lamp. Tiny stars circle inside the glass without a flame.
M|마력은 그대로구나. 다만 네가 불을 부르면 이젠 별이 대답하는 모양이야.|Your magic is still here. But when you call for fire, the stars answer.
D|다시 불을 피울 수 있을까요?|Will I ever make fire again?
M|나도 이런 건 처음이다. 왕도 마법학회에 이 등잔을 만든 친구가 있어. 만나 보겠니?|I’ve never seen this. A friend at the capital’s Magic Society made this lamp. Will you go see her?
D|네. 제 손으로 다시 촛불 하나는 켜 보고 싶어요.|Yes. I want to light a candle with my own hands again.
M|그럼 이 편지를 가져가렴. 그리고 그 지도도. 오늘 겪은 일을 너만큼 잘 아는 사람은 없단다.|Take my letter. And that map. Nobody knows what happened today better than you.
""", actor='M', item='intro', rest=True)
event('morning', HOME, (8,11), '아침의 배낭 두 개|Two packs at dawn', '동쪽 길에서 왕도로 출발하자.|Take the east road to the capital.', """
|다음 날 아침. 문 앞에 놓인 커다란 배낭 뒤로 흰 꼬리가 흔들린다.|Morning. A white tail waves behind an enormous pack.
N|내가 가자고 했으니까 나도 끝까지 같이 갈게.|I asked you up that hill. I’ll see this through with you.
D|어제 지도 좀 펴 봐.|Show me yesterday’s map.
|왕도에 이르는 길에 밤새 별표가 여섯 개나 늘었다.|Six new stars dot the road to the capital.
D|……이건 또 무슨 주문이야?|…What spells are these?
N|첫 번째는 강 한가운데 있는 빵집. 밀물이 들면 배를 타야 들어갈 수 있대!|The first is a bakery in the river. At high tide you can only get there by boat!
D|일단 첫 번째까지만이야.|Just the first one. For now.
""")
event('road', HOME, (34,16), '왕도로 출발|Set out', '제1장 끝 · 다음 목적지는 물안개 나루다.|End of Chapter 1 · Next stop, Mist Ferry.', """
N|단비야, 잔은 챙겼어?|Did you pack the cups?
D|응. 넌 성냥 챙겼어?|Yes. Did you pack matches?
N|두 갑이나!|Two boxes!
|제1장　별을 주우러 가자!　끝|Chapter 1   Let’s Catch a Star!   End
""")
tests = dict(common=[dict(id=e['id'], lose='battle' in e, save=e['id'] in ('pack','stone','fall','letter'))
                     for e in events[:-1]],
             branches=[dict(steps=[dict(id='road')], party=[ids['D'],ids['N']])])
