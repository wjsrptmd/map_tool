# 제1장 · 별을 주우러 가자!

[장면별 대본](../story/chapter1_story.md)과 [전체 이야기](../story/story.md)를 바탕으로 만든 플레이 구간이다. 루나가 샘물 언덕 집에서 어머니와 아침을 맞는다. 처음에는 루나 한 명만 파티에 있다. 나루와 함께 왕도로 출발해 다음 목적지인 물안개 나루를 표시하면 1장이 끝난다.

## 플레이

- 프로젝트 폴더에서 `x64\Release\map_tool.exe`를 실행한다. 인물이나 황금빛 돌은 직접 클릭한다. 인물이 없는 길목은 바닥의 작은 별을 클릭한다. 현재 목표는 메뉴의 여행 수첩에서 확인한다. 가까이에서 상호작용 키를 눌러도 된다. 기본 키는 Space다.
- 집에서 푸른 발판을 눌러 밖으로 나간다. 구역 사이 흙길의 마지막 칸까지 바깥쪽으로 걷거나 그 칸을 클릭하면 자동으로 다음 맵으로 넘어간다. 두 칸 폭의 길에서 걸어온 쪽을 유지한다. 구역 이동은 진행 기록을 바꾸지 않는다.
- 걷는 주민은 화면에 보이는 캐릭터를 클릭한다. 주민이 걷던 한 칸을 마치고 기다리면 루나가 옆 칸으로 다가간다. 가까이에서 Space로 말을 걸 수도 있다. 대화가 시작되면 서로 마주 보고, 대화가 끝난 뒤에도 같은 장면에 남는 주민은 그 자리에서 다시 움직인다.
- 두 전투 모두 루나의 첫 턴에 **기술 → 파이어볼 → 적**을 선택한다. 늑대전의 첫 대상을 확정할 때 같은 칸의 주문이 별똥별로 바뀐다. 패배하면 표식을 다시 선택한다. 승리한 경우에만 바뀐 주문을 저장 기록에서 복원한다.
- 나루는 1장 내내 치유의 손길만 갖는다. 루나가 쓰러졌다 깨어날 때와 스승의 소개장을 받고 다음 날로 넘어갈 때 두 사람의 HP와 MP가 모두 회복된다.
- 산에서 돌아오면 별바라기 언덕에서 나루터를 거쳐 빵집 광장으로 간다. 잎사귀 문양과 분재가 있는 집에서 스승에게 소개장을 받는다. 다음 날 샘물 언덕 집 앞에서 나루를 만나 강가 나루터의 남쪽 길로 떠난다.

## 마을 네 구역과 마을 밖 언덕

[시작 장면](../tmp/story-preview/spring_morning.png)에서 어머니와 이야기한 뒤 [샘물 언덕](../tmp/story-preview/spring_hill.png)으로 나간다. 꽃창 골목과 빵집 광장 중 어느 쪽으로 가도 강가 나루터에 닿는다. 주민과의 대화는 선택 사항이다. 나루가 합류한 뒤에도 네 주민을 다시 만날 수 있다.

| 장소 | 맵 좌표 | 만나는 인물 | 건물과 길 |
|---|---|---|---|
| 샘물 언덕 | (2, 1) | 우물가 아이 | 두 단 위 루나의 집, 약초꾼의 집 |
| [꽃창 골목](../tmp/story-preview/blossom_lane.png) | (3, 0) | 나루 엄마 | 나루의 집, 나무 조각가의 집 |
| [빵집 광장](../tmp/story-preview/bakery_square.png) | (2, 2) | 빵집 주인 | 빵집, 스승의 집, 양봉가의 집 |
| [강가 나루터](../tmp/story-preview/river_landing.png) | (3, 2) | 낚시꾼 | 낚시꾼의 집, 직조공의 집, [돌다리](../tmp/story-preview/bridge.png) |
| [마을 밖 별바라기 언덕](../tmp/story-preview/blue_door.png) | (4, 2) | 집 안의 지도 할아버지와 나루 | 세 단 위 파란 지붕 집, 동쪽 산길 |

[구역별 지형과 길](../chapter1/village.py)의 `LINKS`에 왕복 경로를 한 번씩 정의한다. `EDGES`에 길과 맞닿는 양쪽 경계 칸을 지정한다. [샘물 언덕 쪽](../tmp/story-preview/edge_square_to_spring.png)과 [빵집 광장 쪽](../tmp/story-preview/edge_spring_to_square.png)에서 양방향 도착 위치를 확인할 수 있다. 각 구역은 24×20칸이고 높이는 한 번에 한 단씩 바뀐다. 집 전체와 문턱은 같은 높이에 둔다.

## 흰여우 마을의 집

열 채 모두 문을 클릭하거나 문 앞에서 Space를 눌러 들어간다. 실내의 푸른 발판으로 나가면 들어왔던 집의 문 앞으로 돌아온다. 어느 집에서든 저장하고 이어서 탐색할 수 있다.

[이끼 지붕 집 아홉 채의 실내](../resources/sampleImages/white_fox_interiors.png)에는 집마다 살펴볼 수 있는 소품이 하나씩 있다. 소품을 클릭하거나 가까이에서 Space를 누른다. 소품을 조사해도 이야기 진행 상황과 소지품은 그대로다.

| 외관 | 실내 | 살펴볼 소품 | 맵 좌표 |
|---|---|---|---|
| 흰 들꽃 | 루나의 집 | 찻잔 두 개와 주전자가 놓인 찻상 | (3, 4) |
| 분홍 꽃창 | 나루의 집 | 여행 가방 | (4, 4) |
| 밀 바구니 | 마을 빵집 | 빵 진열대 | (5, 4) |
| 잎사귀 문양과 분재 | 스승의 집 | 등잔과 마법서 | (6, 4) |
| 장작더미 | 나무 조각가의 집 | 나무 여우 | (7, 4) |
| 장미 덩굴 | 직조공의 집 | 물레 | (8, 4) |
| 말리는 약초 | 약초꾼의 집 | 약초 화분 | (9, 4) |
| 벌통 | 양봉가의 집 | 꿀단지 | (10, 4) |
| 쌍창 | 낚시꾼의 집 | 낚시 바구니 | (11, 4) |

[집별 설정](../chapter1/houses.py)에 문턱과 클릭 영역, 실내 크기, 가구와 조사 위치를 지정한다. 저장 데이터에서 맵 좌표로 집을 찾으므로 목록 순서가 달라져도 각 집의 좌표를 유지한다. 실내 배경은 133~141번, 가구는 142~150번이다.

`--demo-self-test`는 각 집의 출입, 소품 조사, 실내 저장과 복원, 키보드 및 마우스 재입장을 확인한다. 실내 화면은 `tmp/story-preview/house_이름.png`, 귀환 화면은 `door_이름.png`에 남는다.

## 지도 할아버지의 집

강가 나루터의 돌다리를 건너 흙길 끝까지 걸어 마을 밖으로 나간다. 별바라기 언덕에서 파란 지붕 집의 문을 클릭하거나 문 앞에서 Space를 누르면 [실내](../tmp/story-preview/mapmaker_entry.png)로 들어간다. 푸른 발판과 계단을 이용하면 언덕 위의 문 앞으로 돌아온다.

- 벽의 지도와 지구본을 살펴보거나 지도 할아버지와 대화할 수 있다. 나루를 만나기 전에 나가도 이야기는 진행되지 않는다.
- 탁자나 흰 꼬리를 클릭하면 루나가 다가간다. [나루의 첫 대사](../tmp/story-preview/mapmaker_naru.png)에서 꼬리를 나루의 전신으로 바꾸고, 대화를 마치면 나루가 합류하고 지도를 받는다. 이후 다시 들어와도 이 보상은 한 번만 지급한다.
- 언덕은 맵 (4, 2), 집 안은 맵 (2, 4)이다. [필드 배치](../chapter1/world.py)에서 9×9칸짜리 실내(132)와 탁자(131)의 위치를 지정한다. 실내 벽과 가구는 오브젝트의 충돌 영역을 사용한다. 화면에는 전체 실내가 보이며, 나가면 원래 배율로 돌아온다.
- [이벤트 정의](../chapter1/scenario.py)에서 `map_in`과 `map_out`은 양방향으로 반복 가능한 `door` 이벤트다. `at`은 루나가 서는 문턱, `hit`은 해당 칸에서 화면에 투영한 기준점에 대한 픽셀 단위의 사각형이다. `to`와 `facing`은 도착 위치와 방향이다. 출입에 걸리는 시간은 어두워지는 구간과 밝아지는 구간을 합해 약 0.4초다.
- 출입은 진행 기록에 추가하지 않는다. 기존 `pack` 이벤트가 실내에서 한 번만 실행된다. 저장 위치를 복원할 때는 반복 가능한 문을 통해 해당 맵에 도달할 수 있는지 검사한다. `--demo-self-test`는 입장, 합류 전 퇴장, 합류 후 재방문, 실내 저장과 복원, 언덕 귀환을 검사한다.

## 리소스와 검증

프로젝트 폴더에서 실행한다. 설치 시 변경되는 기존 파일은 `backups/chapter1-날짜-시각` 아래에 상대경로 그대로 보관한다. 저장 번호는 102다.

```powershell
python -B chapter1/install.py
.\x64\Release\map_tool.exe --demo-self-test
```

- [대사](../chapter1/dialogue.py)에는 한국어와 영어가 한 줄씩 짝지어 있다. 대본을 바꿀 때 함께 갱신한다.
- [이벤트](../chapter1/scenario.py)에서 표식, 진행 조건, 전투 도중 대사, 장면 효과, 재시도와 저장 테스트를 정한다.
- [필드](../chapter1/world.py)와 [설치 코드](../chapter1/install.py)에서 지형과 전투 배치, 기술 수치, 번역 리소스를 관리한다.
- 스크린샷은 `tmp/story-preview`에 기록된다. `1.png`는 자유 탐색, `creek_opening.png`는 첫 명령, `fall.png`는 별똥별, `16.png`는 출발 직후다.

## 이미지 생성 기록

루나와 나루의 전후면 비교 그림을 인물과 적의 화풍 기준으로 사용했다. 건물과 소품은 기존 중형 주택, 전나무, 바위를 참조했다. 각 그림은 투명 배경으로 생성했다. 인물은 발 위치를 맞춰 64×64 프레임으로 가져왔고, 적은 방향별 네 프레임으로 분리했다.

### 마을 주민

Game sprite resource, transparent landscape image with exactly SIX separate full-body NPCs evenly spaced in a 3 columns x 2 rows grid with ample transparent margins. Same style and proportions as the two reference characters, original white fox village. Small 48px Japanese RPG walking game pixel art, orthographic front view standing facing straight to camera neutral pose hands down feet together visible, giant heads and small bodies, chunky crisp square pixels, dark brown outline, tiny bright eyes, ivory white hair, small matching pointy white fox ears with pink insides and one fluffy white fox tail behind each person. Distinct warm fantasy country village clothing. Row 1 left: kind mother with white hair in a bun, coral apron and green dress. Row 1 center: cheerful stocky male baker white hair moustache white apron over golden brown shirt. Row 1 right: little white fox CHILD with bright yellow top and short fluffy hair. Row 2 left: middle aged fisherman with rolled sleeves and teal vest and gray mustache. Row 2 center: kindly old grandfather map maker with round spectacles long white beard and brown leather vest. Row 2 right: wise senior magic teacher woman wearing long royal purple robe with gold trim and white braided hair. No visible items in hands. All from the same village. No humans without white fox ears and tail. No perspective, no text, no labels, no ground shadow, no scenery, no borders, no background.

### 마을 주민의 이동과 방향

[주민별 설정](../chapter1/characters)의 `character.json`에서 `move.radius`는 처음 선 자리부터 허용하는 상하좌우 거리의 합이고 `move.speed`는 초당 이동하는 칸 수다. 주민은 걸음을 마칠 때마다 0.5~2초 동안 쉰다.

| 주민 | ID | 이동 범위 | 초당 이동 |
| --- | --- | --- | --- |
| 루나 엄마 | 00000131 | 1칸 | 1.25칸 |
| 나루 엄마 | 00000125 | 2칸 | 1.55칸 |
| 빵집 주인 | 00000126 | 2칸 | 1.45칸 |
| 우물가 아이 | 00000127 | 2칸 | 1.95칸 |
| 낚시꾼 | 00000128 | 1칸 | 1.25칸 |
| 지도 할아버지 | 00000129 | 1칸 | 1.15칸 |
| 스승 | 00000122 | 1칸 | 1.30칸 |

[동작 미리보기](../tmp/story-preview/villagers.png)의 열은 표와 같은 순서다. 캐릭터마다 64×64 픽셀의 앞모습과 뒷모습을 만들고 좌우 반전으로 네 방향을 표현했다. 발 기준점은 (32, 60)이다. 걷기는 한 칸의 진행률에 따라 네 프레임을 재생한다.

#### 앞모습

A game production sprite sheet for the SIX exact white fox villagers in the attached reference, same clothes, hair, tails, color scheme, chunky 48px pixel art, clean dark edge pixels, transparent background. Recompose as a WIDE landscape grid of exactly SIX COLUMNS and THREE ROWS, 18 separate full-body sprites. Each column shows a single individual three times; same six characters in exactly same left-to-right order on every row. Column 1 mother white bun with vermilion ribbon and coral apron over dark green dress, column 2 stocky baker with white mustache cream apron over mustard shirt, column 3 short little child in yellow top red neck bow and brown shorts, column 4 mature fisherman with short white hair teal vest and mustache, column 5 elderly mapmaker with round glasses white beard brown vest, column 6 purple-and-gold robed lady mage with long white braid. All six have little white fox ears and one white fluffy fox tail. Keep original age, face, proportions and costume details. The direction of ALL eighteen figures must be identical. All face TOWARD THE VIEWER with a slight but obvious turn toward the LEFT of the screen (southwest in a JRPG). Both eyes visible, three-quarter front-left, placement of faces slightly left and tails peeking out to the right. Never face right or away. Row 1 idle standing, feet together. Row 2 walking stride, left foot forward, right arm forward, legs apart. Row 3 opposite stride, right foot forward and left arm forward. Feet visibly stepping. Keep head, body, and tail totally consistent through all three poses. Tiny chibi, crisp pixel art outlines. Perfectly evenly spaced 6x3 grid, visible blank padding between all figures including tails and generous transparent outer margins. No floor, no shadow, no items, no scenery, no gridlines, no text.

#### 뒷모습

A game production sprite sheet for the SIX exact white fox villagers in the attached reference, same clothes, hair, tails, color scheme, chunky 48px pixel art, clean dark edge pixels, transparent background. Recompose as a WIDE landscape grid of exactly SIX COLUMNS and THREE ROWS, 18 separate full-body sprites. Each column shows a single individual three times; same six characters in exactly same left-to-right order on every row. Column 1 mother white bun with vermilion ribbon and coral apron over dark green dress, column 2 stocky baker with white mustache cream apron over mustard shirt, column 3 short little child in yellow top red neck bow and brown shorts, column 4 mature fisherman with short white hair teal vest and mustache, column 5 elderly mapmaker with round glasses white beard brown vest, column 6 purple-and-gold robed lady mage with long white braid. All six have little white fox ears and one white fluffy fox tail. Keep original age, face, proportions and costume details. The direction of ALL eighteen figures must be identical. REAR VIEW sprite sheet. Draw all eighteen characters from BEHIND facing AWAY from us, slightly to the LEFT of the screen, northwest direction, three quarter BACK VIEW. The backs of their white-haired heads, outfits from behind, apron bows and white fox tails curling from the lower backs toward the right are visible. Absolutely no faces, eyes, noses, mustaches or beards visible because we see only their BACKS. Never turn around. Row 1 idle standing, feet together. Row 2 walking stride, left foot forward, right arm forward, legs apart. Row 3 opposite stride, right foot forward and left arm forward. Feet visibly stepping. Keep head, body, and tail totally consistent through all three poses. Tiny chibi, crisp pixel art outlines. Perfectly evenly spaced 6x3 grid, visible blank padding between all figures including tails and generous transparent outer margins. No floor, no shadow, no items, no scenery, no gridlines, no text.

#### 반대 발을 내딛는 동작

Opposite step animation frames for an original JRPG. Draw ONLY 12 full body sprites, a strict 6 columns by 2 rows grid on transparent background. WIDE canvas. Reference A shows all the left leg steps facing viewer, reference B shows left leg steps from behind. Need NEW complementary stride poses with the OTHER foot. Keep the precise same character identities, outfits, hair, tails, pixel art style, same order and scale as the references. KEEP everyone facing screen LEFT with tail peeking out on screen right. SWAP leg and arm action relative to both references. Each pose shows the boot on the SCREEN RIGHT side, underneath the tail, enlarged as it steps forward, visible sole, and the boot on screen left small, tucked back under the body, toe down. RIGHT side arm swung forward in front of body, LEFT side arm back. Visible motion across the hips and skirt. Top row = front-left faces visible, same characters as image A in this new step pose, all looking to screen left. Bottom row = 3/4 back view looking away towards upper left, same characters as image B with the right-hand-side boot lifted and visible sole. Exactly 6 in each row. Left to right both rows: green mother coral apron with bun, baker white apron, yellow child, teal fisherman, bearded mapmaker in tan, purple sorceress with braid. Preserve six distinct silhouettes, bright white hair and tails. Use crisp coarse pixels, blank transparent background, no labels, no ground, no shadow. All full feet visible with ample transparent space around each sprite.

### 물슬라임과 산늑대

Draw a SQUARE transparent RPG game enemy sprite sheet. Attached small white fox heroes are ONLY a guide to pixel-art scale, chibi proportions, deep warm dark outline and style. Draw ONLY monsters in a strict uniform 4 columns x 4 rows grid, SIXTEEN isolated animated frames evenly spaced in a square. Each sprite centered with generous empty padding, same baseline per row. Each row shows 4 consecutive subtle breathing poses of the SAME creature, dip then rise, fixed feet. Orthographic slightly top-down three quarter view. Chunky crisp pixel art, at 48 pixel resolution per design, cute but wild. Row 1 four small glossy round bright sky-blue WATER SLIMES, expressive dark oval eyes and mouth, tiny bubbles inside, facing front left. Row 2 same four water slimes from BEHIND facing away to upper left with no face. Row 3 four stout quadruped MOUNTAIN WOLVES facing front left, charcoal grey coats, amber eyes, triangular ears, expressive white muzzles and white chests, bushy tails, on four paws. Row 4 same four wolves FROM BEHIND facing away to upper left with tails, back of head. No humans, no labels, no shadows, no grid lines, no text, no scenery, completely transparent background.

### 파란 지붕 집, 우물, 그을린 소나무, 황금빛 돌

Create a transparent square 2 by 2 grid of four separate pixel art props for an isometric fantasy JRPG. The references are the exact style, isometric camera and palette. Each prop entirely contained in its own quadrant, centered with generous margin of at least 10 percent on ALL sides. Crisp chunky pixel art on transparent background. No text. Top LEFT a full two-storey wattle and daub cartographer's cottage like original but richly BLUE cobalt shingled roof with a chimney, a tiny gold compass rose emblem above front door, warm lit windows. Door facing southwest. Top RIGHT a simple charming village water well with circular grey stone base, visible blue water in the well, rustic wooden posts and small red tile peaked roof, pail on rope. Bottom LEFT a tall green pine tree with snapped-off top, topmost trunk splintered with a few exposed pale wood spikes, one side of the tree branches scorched black as if grazed by a meteor, a broken bough near the foot. Bottom RIGHT a small luminous golden pebble with a tiny bright white star-shaped glint, gold light radiating in fine lines sitting in a shallow blackened crater of dark loose rock and soil seen in the same isometric angle. No other surrounding ground or grass, no borders or shadows, no humans or animals.

### 흰여우 일족의 건축 양식

흰여우 일족은 돌을 쌓아 집의 기초를 다지고, 나무 기둥 사이에 밝은 흙벽을 세운 뒤 두툼한 이끼로 지붕을 덮는다. 용마루에는 통나무를 얹고 처마 끝에는 이끼가 조금 늘어지게 둔다. 광장에 있는 흰 들꽃 집(114)이 기본형이다. [집 아홉 채 비교](../resources/sampleImages/white_fox_moss_roofs.png)

집마다 사는 이의 생활이 엿보이도록 꽃의 종류, 굴뚝 위치, 다락창, 현관 장식을 조금씩 바꾼다. **지도 할아버지의 파란 지붕 집(110)은 예외다.** 강 건너에서도 알아볼 수 있도록 푸른 지붕과 문 위의 금색 별을 유지한다.

- [작은 집 원본](../resources/sampleImages/object_masters/white_fox_moss_huts.png)은 왼쪽 위부터 가로 순으로 장작더미(120), 분홍 꽃과 붉은 문(121), 벌통과 노란 꽃(122), 말리는 약초(123)로 구별한다.
- [중형·대형 집 원본](../resources/sampleImages/object_masters/white_fox_moss_houses.png)은 같은 순서로 장미 덩굴 집(124), 쌍창 집(125), 밀 바구니와 빵 장식이 있는 빵집(126), 잎사귀 문양과 분재가 있는 스승의 집(127)이다.
- [초기 시안](../resources/sampleImages/object_masters/white_fox_village_houses.png)에서 흰 들꽃 집과 파란 지붕 집을 그대로 사용했다. 초가집(113)과 너와지붕 농가(115)는 이전 시안으로 보관한다.
- [숲 원본](../resources/sampleImages/object_masters/white_fox_village_foliage.png)은 참나무(116), 전나무 무리(117), 들꽃과 고사리(118), 나무 울타리(119)다. 마을 외곽은 나무를 모아 심고 길목에는 키 작은 풀을 쓴다.
- [설치용 오브젝트](../chapter1/objects) 중 114와 124~127은 지붕, 앞벽, 옆벽을 나누어 그린다. 세 조각을 합치면 `prop.png`와 정확히 일치해야 한다.

[빵집 광장](../tmp/story-preview/bakery_square.png)과 [언덕 위 파란 지붕 집](../tmp/story-preview/2.png)에서 실제 크기와 시야를 확인한다. [나루터 남쪽 길](../tmp/story-preview/16.png)에서는 루나와 나루가 모두 보여야 한다.
