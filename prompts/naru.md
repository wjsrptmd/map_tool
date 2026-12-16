# 나루 · 흰여우 탐험가

[루나와 나루의 이야기](../story/story.md)에 등장하는 나루는 루나와 함께 자란 흰여우다. [채택한 원본](../resources/sampleImages/danbi_01_warm.png)의 호박색 눈, 웃는 입매, 바깥으로 뻗치는 흰 단발, 붉은 리본과 청록색 망토를 유지했다. 귀는 루나의 최종 크기에 맞췄다. 등에 갈색 가죽 백팩 하나만 메고 손은 비운다. 지도와 붓, 옆가방은 그리지 않는다.

[정면 원화](../resources/characters/00000121/sources/naru.png) · [루나와 나루의 비교](../resources/characters/00000121/previews/luna_naru.png) · [필드 대기](../resources/characters/00000121/previews/naru_idle.gif) · [걷기와 전투](../resources/characters/00000121/previews/naru_actions.gif)

## 게임 적용

- 나루의 1장 ID는 `00000121`이고 이름 키는 `character.00000121.name`이다. [게임 정의](../resources/characters/00000121/character.json)와 [1장 배포용 정의](../chapter1/characters/00000121/character.json)는 같은 여덟 장의 시트를 쓴다. 한 칸은 64×64픽셀이다. 앞과 뒤를 수평 반전해 네 방향으로 표시한다.
- [필드 원본](../resources/characters/00000121/sources/naru_field.png)은 몸과 백팩 레이어다. 두 행은 각각 앞, 뒤이며 첫 칸은 정지, 다음 네 칸은 보행이다. 보행은 8fps로 재생하고 발을 내디딜 때 꼬리 각도를 조금씩 바꾼다.
- [전투 원본](../resources/characters/00000121/sources/naru_battle.png)에는 꼬리가 포함돼 있다. 위에서부터 대기 앞·뒤, 피격 앞·뒤다. 대기는 4fps로 반복하고 피격은 10fps로 한 번 재생한다. 보행과 전투에서 발 기준점은 (32, 60)이다.
- [1장 설치 코드](../chapter1/install.py)는 나루가 등록되지 않았거나 기존 문지기 그림을 빌려 쓰던 경우 [전용 리소스](../chapter1/characters/00000121/)를 읽는다. 이미 전용 그림이 있으면 유지한다.

## 필드 대기 동작

[루나의 꼬리 곡선과 재생 기준](danbi_idle_tail.md)을 쓴다. 나루의 꼬리 뿌리는 백팩 바로 아래인 앞 (35.85, 50.2), 뒤 (35.17, 50.2)에 붙는다. 앞에서는 몸이 꼬리를 가리고, 뒤에서는 꼬리가 등 아래로 지나간다. 발 기준점은 (35, 62)에 고정한다.

[앞 자세](../resources/characters/00000121/sources/naru_idle_front_keys.png)와 [뒤 자세](../resources/characters/00000121/sources/naru_idle_back_keys.png)의 첫 칸을 0번으로 센다. 0번 10칸 → 1~4번 → 5~40번 두 번 → 41~48번 → 0번 19칸이다. 113프레임을 14.4fps로 반복한다. 한 왕복은 2.5초, 전체 주기는 약 7.85초다.

앞모습은 49번과 50번의 눈 부분만 해당 프레임에 합성한다. 나루의 눈 범위는 x=27~41, y=29~33이다. 17·18·68·104번은 눈을 감고, 19·69·70·105·106번은 반쯤 뜬다.

## 내장 imagegen 생성 프롬프트

### 정면 원화

첫 번째 입력은 채택한 원본, 두 번째는 [루나 원화](../resources/characters/samples/danbi_02_satchel_source.png)다.

Edit image 1, the warm original transparent pixel art of Naru, for her definitive front-facing JRPG character sprite. Image 2 is her friend Luna, a guide ONLY for the size of their white fox ears. Output Naru alone. Keep the adorable warm expression, little smile, blush, amber-gold eyes, swept wavy white bob with upturned tips, small vermilion bow at her temple, red knot at neckline, teal cape and tunic with cream trim, ivory puff sleeves, brown shoes and ONE fluffy white fox tail of the first character exactly as they are. The two precise changes to image 1 are:
1. Make her white fox ears a bit smaller like the ears on image 2. Pull the outer edges slightly inward, lower tips and maintain the peach interiors and fluffy lavender ear tips. Preserve the cute pointed fox shape.
2. Replace the small hip satchel, diagonal crossbody strap, all paper, map scroll and brush with ONLY a medium-sized warm cognac brown leather travel backpack, worn properly on her back using two shoulder straps. From the front show the two short leather shoulder straps with small gold buckles over her green cape, one on each shoulder, and a glimpse of the pack behind her upper arms. Closed backpack, nothing hanging out, both little hands completely empty and relaxed. Plain horizontal waist belt is fine. No cross-body belt, side bags, other equipment or props.
Same square transparent canvas, full body front view of Naru centered at exactly the same scale, tidy dark plum pixel outlines, same pixel sizes, no text or background, no ground shadow.

### 필드 시트

첫 번째 입력은 나루 정면 원화, 두 번째는 [루나의 필드 동작](../resources/characters/00000001/sources/danbi_field.png)이다.

Use image 1 as the definitive character design of NARU, our original white fox girl. Preserve the cheerful tiny smile, golden amber eyes and blush, swept fluffy white bob flicking out at the sides, red ribbon at temple, SMALL pointed white fox ears with pale lilac tips, teal green explorer tunic and short green cape with cream trim, red bow at neck, white puff sleeves, brown belt and boots. The ONLY gear is the closed warm brown leather BACKPACK on her back with paired shoulder straps and brass buckles, flap with small clasp. From behind the backpack must be prominent, centered on her upper back just below her hair. Empty hands, no map, no tools, no accessories attached to pack, NO crossbody strap, side bag, star pin or blue clothes. Image 2 is a POSE AND LAYOUT template only, replace its model completely with Naru. Match image 1's compact shorter fox ears. Cute chunky pixel clusters with thin deep plum outlines in a retro RPG style, in-game sprite proportions, camera looks slightly down. Transparent background with true alpha, no shadows or scenery or text, no borders or grid lines, leave transparent gaps around complete bodies.
Produce a wide 2:1 FIELD animation atlas EXACTLY 2 rows by 5 columns, TEN individual sprites, each full body isolated in its own equal cell, head and boots entirely inside cell. IMPORTANT LAYER SPECIFICATION: this sheet is the BODY layer only. In all ten cells OMIT THE FOX TAIL entirely, because the game draws the animated white tail as a separate layer. Keep the fox ears on head. No tail visible in either row. Top row diagonal towards lower LEFT, front 3/4 face with both eyes visible. Bottom row towards upper LEFT, back view showing backpack and back of hair with no face visible. Never turn to face right. Each row: 1 standing feet evenly planted and arms hanging, 2 broad walking step one foot forward, 3 passing step feet together, 4 opposite broad stride with the OTHER leg forward and OTHER arm swinging ahead, 5 other passing step. Match the exact walking limb positions of template 2. All poses same size on the same foot baseline.

### 전투 시트

첫 번째 입력은 나루 정면 원화, 두 번째는 [루나의 전투 동작](../resources/characters/00000001/sources/danbi_battle.png)이다.

undefined
Square combat atlas EXACTLY FOUR ROWS of FOUR full body sprites each. 16 individual evenly spaced sprites as in template 2, whole body in every cell, all with ONE fluffy white fox tail curved out to viewer's right from the lower back below the backpack. Same size and foot baseline across poses, plenty of clear gaps. Looking slightly down like an isometric JRPG. Rows 1 and 3 are front three quarter facing lower LEFT, both eyes visible. Rows 2 and 4 are rear three quarter facing upper LEFT, back of hair and leather backpack visible, NO FACE. Row 1: four subtle breathing ready poses, empty hands raised a little, slight tail movement, blinks on fourth frame. Row 2: same four poses from behind. Row 3: four reacting to damage poses from the front, first brace, second flinch leaning back ears flattened eyes squeezed shut, third bend forward and crouch, fourth recover to ready. Row 4: same four damage poses from behind. No weapons or effects or props. The backpack should stay on her back throughout all actions.
