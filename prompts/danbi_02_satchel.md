# 단비 2안 가방 수정

내장 이미지 생성 도구로 빵과 포장 천이 보이는 시안을 수정했다. [완성 원화](../resources/characters/samples/danbi_02_satchel_source.png)는 투명 배경의 PNG다.

## 편집 프롬프트

Edit the supplied transparent pixel art sprite of Danbi in a single small region at viewer's left hip. Remove the golden bread roll completely. Remove ALL of its little white and striped wrapping. Keep ONLY the original small, closed, plain brown leather crossbody satchel, flap neatly shut with the same gold clasp and the same brown strap. The top edge of the bag is closed. Absolutely nothing protrudes from it or is attached to it. Where the roll used to be, restore the unobstructed blue tunic matching the surrounding fabric. No objects added. No food, cloth sticking out, scroll, brush, charm, or decorations.
Everything else stays as in the input. Match the original Danbi exactly outside this small edit, especially her quiet neutral face, icy blue eyes, white fox ears, straight silver-white hair, navy ribbon with silver star pin, single fluffy white tail, navy cape and collar, blue tunic, limbs, boots. Same front-facing stance, tiny empty hands, aligned feet, scale, square frame and coarse pixel art style. Crisp square pixels and outlines. Entire character including ear tips and shoes within the borders. Preserve true transparent background, no shadows, text or scenery.

## 게임 적용

캐릭터 ID `00000001`을 유지한다. [캐릭터 정의](../resources/characters/00000001/character.json)에 연결된 앞·뒤 시트 8장을 사용한다. [게임 화면](../resources/characters/00000001/previews/danbi_ingame.png)은 새 게임, 저장 불러오기, 전투 화면에서 각각 단비 주변을 잘라 나란히 놓은 것이다. [동작 모음](../resources/characters/00000001/previews/danbi_frames.png)에서 정지와 보행, 대기, 피격 동작을 확인할 수 있다.

- [필드 원본](../resources/characters/00000001/sources/danbi_field.png)은 첫째 줄이 앞모습, 둘째 줄이 뒷모습이다. 각 줄에서 첫 칸은 정지, 다음 네 칸은 8fps 보행이다.
- [전투 원본](../resources/characters/00000001/sources/danbi_battle.png)은 위에서부터 대기 앞·뒤, 피격 앞·뒤 순서다. 대기는 4fps로 반복하고 피격은 10fps로 한 번 재생한다.
- 프레임은 64×64 투명 PNG다. 정지 자세는 상태창 초상화 범위에 맞춰 중심을 (35, 62)에 두고 나머지 동작은 (32, 60)에 둔다. 앵커 바로 윗줄에 발바닥이 닿는다.
- 아래 프롬프트는 모두 내장 이미지 생성 도구에 사용했다. 필드와 전투 시트는 가방만 멘 단비의 기준 원화를 참조했다. 보행 수정에는 첫 번째 필드 시트를 입력했다.

### 필드 시트

Reference image 1 is the definitive original character art for Danbi. Make a production-ready pixel art sprite atlas for an isometric JRPG game, faithfully translating the EXACT SAME character into the specified sprites. Transparent background with true alpha. No lettering, numbers, grid lines, labels, decorations, ground shadows, scenery or effects. Keep the gorgeous chibi pixel art design at the reference proportions, clean chunky clusters for a 54-pixel-tall sprite, dark eggplant outer pixel outline. Identical head size, body size, clothes and colors in each cell. Silver white bob-cut hair, two large pointy white fox ears with soft peach interiors, ice-blue eyes with dark lashes and cool reserved expression, small navy blue ribbon with four-point silver star at her temple, navy short cape with icy-blue trim and silver diamond clasp, blue tunic with white hem over dark leggings, brown ankle boots, single white fluffy tail with pale lavender shading curving out toward screen right. Only accessory carried is the SMALL CLOSED brown leather crossbody satchel worn at her hip, with a gold square clasp. Absolutely nothing held in either hand. No bread, no map, no brush, no weapons.
This is a camera looking slightly down, about 20 degrees, fixed angle. For FRONT views both eyes visible, 3/4 view facing diagonally toward LOWER LEFT of the screen, her nose points left. For BACK views she is facing diagonally toward UPPER LEFT, we see the back of her head, NO FACE, blue cape and one white fox tail clearly visible behind, boots point left. Never facing right. Place EACH entire full character alone in its own uniform invisible cell, horizontally centered and same foot baseline, with breathing room. All ears, tails and toes must fit, ample transparent gutters between sprites and around the canvas. Count carefully. Wide landscape 2:1 aspect ratio sprite sheet, exactly TEN complete sprites, arranged in TWO rows and FIVE equal columns. ROW ONE is only front three-quarter views. ROW TWO is only back three-quarter views. Both rows repeat this exact sequence: column 1 standing relaxed feet even, arms down. Columns 2,3,4,5 are exactly four contrasting WALK CYCLE poses at 8fps moving toward screen left. Column 2 broad stride, near boot extended ahead to the left, far boot reaching back to the right, opposite arm forward. Column 3 feet passing together under body, rear foot lifted off ground, head rises. Column 4 opposite broad stride, far leg now extended ahead to the left, near leg trailing to the right, opposite arm forward. Column 5 alternate passing step, other foot raised, head rises. Clearly vary the arms and legs of each frame, cape and tail bob gently, keep her head, eyes and proportions very consistent. Heroes must be full-length, not cut off. Exactly 5 across and 2 down.

### 보행 수정

Edit the supplied original game walk-cycle sprite sheet. A single pose correction in the fourth column. Preserve the exact existing transparent atlas with the same 5 columns and 2 rows, identical camera angle, pixel art scale, face, hair, ears, ribbon, satchel and fluffy white tail. Keep columns 1, 2, 3 and 5 exactly as they are. The fourth column currently incorrectly repeats the second column's stride, like skipping instead of alternating. In BOTH ROWS change ONLY the fourth sprite, the second sprite FROM THE RIGHT. It must show the other half of a natural walking cycle. Maintain same head position and angle, shoulders and feet still facing screen left, no flipping of the character, correct positions of the bag and tail.
TOP ROW, column 4: the arm on the RIGHT side of the picture is now swinging FORWARD, visibly crossing her torso to the left over the chest and over the satchel's diagonal strap. Her hand is at the center of the chest. The arm on the left of the picture is swinging back tucked behind the bag. The far boot at viewer's left takes the long step ahead to the left, the NEAR boot at viewer's right trails to the right toward the tail, bent at knee, heel up.
BOTTOM ROW, column 4: show this opposite walking stride from behind, her closer arm with white sleeve has swung BACKWARD toward screen RIGHT so the little fist appears in front of the top of the tail to the right of the torso. The left arm has disappeared from sight behind the cape. Front foot at left, trailing heel raised high behind on right. Preserve 5x2 structure with space between figures. Transparent background, no shadows or text.

### 전투 시트

Reference image 1 is the definitive original character art for Danbi. Make a production-ready pixel art sprite atlas for an isometric JRPG game, faithfully translating the EXACT SAME character into the specified sprites. Transparent background with true alpha. No lettering, numbers, grid lines, labels, decorations, ground shadows, scenery or effects. Keep the gorgeous chibi pixel art design at the reference proportions, clean chunky clusters for a 54-pixel-tall sprite, dark eggplant outer pixel outline. Identical head size, body size, clothes and colors in each cell. Silver white bob-cut hair, two large pointy white fox ears with soft peach interiors, ice-blue eyes with dark lashes and cool reserved expression, small navy blue ribbon with four-point silver star at her temple, navy short cape with icy-blue trim and silver diamond clasp, blue tunic with white hem over dark leggings, brown ankle boots, single white fluffy tail with pale lavender shading curving out toward screen right. Only accessory carried is the SMALL CLOSED brown leather crossbody satchel worn at her hip, with a gold square clasp. Absolutely nothing held in either hand. No bread, no map, no brush, no weapons.
This is a camera looking slightly down, about 20 degrees, fixed angle. For FRONT views both eyes visible, 3/4 view facing diagonally toward LOWER LEFT of the screen, her nose points left. For BACK views she is facing diagonally toward UPPER LEFT, we see the back of her head, NO FACE, blue cape and one white fox tail clearly visible behind, boots point left. Never facing right. Place EACH entire full character alone in its own uniform invisible cell, horizontally centered and same foot baseline, with breathing room. All ears, tails and toes must fit, ample transparent gutters between sprites and around the canvas. Count carefully. Square canvas, EXACTLY SIXTEEN complete sprites in a regular 4 by 4 matrix. 4 in each row. Four rows of same-sized sprites. Sprite height around 82% of one cell, leaving fully transparent borders.
ROW 1: FRONT 3/4 idle magic battle stance sequence. Stand planted, one hand slightly in front at chest height, one lower. Eyes open. Frame 1 ready stance. Frame 2 subtle inhale shoulders rise, tail curls up. Frame 3 raised ears and tail. Frame 4 shoulders settle, eyes blink. Same foot position.
ROW 2: BACK 3/4 same magic idle poses, head facing away, same little tail swish.
ROW 3: FRONT 3/4 taking damage reaction sequence in place. Frame 1 bracing for impact. Frame 2 big flinch: leaning back with eyes squeezed tight, ears flattened and arms drawn up, cape flares. Frame 3 bends forward crouching slightly, head down, eyes closed, elbows tucked in, tail drops. Frame 4 straightens up recovering to ready stance, eyes open.
ROW 4: BACK 3/4 taking damage with same four reaction poses, always viewed from behind.
No damage VFX, no symbols, no flashes, no particles. All frames keep feet planted on the same baseline. Exactly 4 columns by 4 rows.

### 필드 대기 동작

**현재 게임에서 단비는 2차로 축소한 귀를 유지하고, 14.4fps로 꼬리를 두 번 연속 왕복한다.** [구현 기준](danbi_idle_tail.md)에 자세 순서와 눈 깜빡임을 기록했다. [게임 시트 미리보기](../resources/characters/00000001/previews/danbi_idle.gif)에서 앞뒤 동작을 볼 수 있다.

#### 이전 10fps 모션 제작 기록

[기존 참고 영상](https://www.youtube.com/shorts/YV0Iy_3F6F8)의 부드러운 리듬을 살리고, [레오파드게코의 꼬리 움직임](https://www.youtube.com/watch?v=h1KDv5UcqBE&t=3s)을 참고해 굴곡이 꼬리 중간에서 끝으로 이어지도록 했다. 꼬리 중심선을 따라 일곱 지점을 잡고 뿌리를 허리에 고정한다. 굵은 중간 부분이 먼저 방향을 바꾸고 가는 끝이 약 0.27초(10fps 기준 2~3프레임) 뒤에 따라오면서 S자가 생긴다. 단비의 대기 자세에 맞춰 꼬리 끝이 머리카락 옆에서 보이도록 했다. 끝은 양쪽에서 속도를 늦추며 같은 길을 되짚는다. 첫 왕복에서 끝의 좌우 이동 폭은 약 19픽셀, 상하 이동 폭은 약 1.5픽셀이다. 두 번째는 좌우 폭을 약 17픽셀로 줄인다. 가장 낮은 털은 y=54, 장화 밑창은 y=61까지 내려온다. [이전 시트 미리보기](../resources/backup/before_danbi_idle_final_2x_20261216/resources/characters/00000001/previews/danbi_idle.gif)

[앞모습](../resources/backup/before_danbi_idle_final_2x_20261216/resources/characters/00000001/sprites/idle/front.png)과 [뒷모습](../resources/backup/before_danbi_idle_final_2x_20261216/resources/characters/00000001/sprites/idle/back.png)은 60프레임을 가로로 잇고 10fps로 6초마다 반복한다. 64×64 칸 안에서 꼬리가 펼쳐질 공간을 확보하려고 7~54프레임의 그림을 왼쪽으로 6픽셀 옮겼다. [캐릭터 정의](../resources/backup/before_danbi_idle_final_2x_20261216/resources/characters/00000001/character.json)의 발 기준점도 이 구간은 (29, 62), 나머지는 (35, 62)로 두어 화면에서 발이 움직이지 않는다. 상태창은 눈을 뜬 첫 칸을 사용한다. 이동하면 보행으로 전환하고, 다시 멈추면 처음부터 재생한다. 전투 대기는 별도 시트를 사용한다.

[앞쪽 동작](../resources/backup/before_danbi_idle_final_2x_20261216/resources/characters/00000001/sources/danbi_idle_front_keys.png)과 [뒤쪽 동작](../resources/backup/before_danbi_idle_final_2x_20261216/resources/characters/00000001/sources/danbi_idle_back_keys.png)은 왼쪽부터 0번이다. 0번은 기본 자세다. 1~48번을 한 번씩 순서대로 재생한다. 좌우로 한 번 왕복하는 데 2초가 걸린다.

| 프레임 | 동작 | 꼬리 자세 번호 |
|---|---|---|
| 0~6 | 멈춘 직후 대기 | 0 |
| 7~16 | 중간이 먼저 휘고 꼬리 끝이 바깥으로 이동 | 1~10 |
| 17~26 | 꼬리 끝이 바깥쪽에서 몸 쪽으로 이동 | 11~20 |
| 27~36 | 몸 쪽에서 다시 바깥으로 이동 | 21~30 |
| 37~46 | 폭을 줄여 다시 몸 쪽으로 이동 | 31~40 |
| 47~54 | 기본 자세로 돌아오며 멈추기 | 41~48 |
| 55~59 | 기본 자세로 복귀 | 0 |

앞쪽 동작의 49번과 50번은 각각 눈을 감은 자세와 반쯤 뜬 자세다. 12~13프레임과 47~48프레임에 눈 부분을 왼쪽으로 6픽셀 옮겨 겹쳐서 꼬리와 독립적으로 깜빡인다.

아래의 쓸기 동작과 꼬리 레이어 프롬프트는 이전 시안의 제작 기록이다.

#### 좌우로 쓸어 내는 동작 제작 프롬프트

내장 이미지 생성 도구에 내려오는 꼬리 원본을 참조 이미지로 전달했다.

Edit the supplied transparent white fox tail sprite atlas to make the six missing poses for a grounded SWING across the ground. Retain the reference's original pixel-art palette and silhouette details. Only six clean, detached white fox tails in a 3 column, 2 row grid, with true transparent empty gutters. Not a whole animal, just 6 tail sprites. Each plume is full, thick fluffy, broad and round in the middle, with a few elegant tufts and a tapered tuft on the ground. Bold dark aubergine outer pixel outline, ivory upper left highlights, soft pale lilac shading down the right side and a deeper lavender along the bottom contour. No shadows, labels, floor, particles, line or other objects.
IMPORTANT: the attachment at the top is the same height in every cell, and every single tail hangs DOWN and rests on the SAME bottom baseline within its cell, as if sweeping along an invisible floor. The bottom touches the ground, the narrow root stays UP. Capture the sequence of swinging laterally through the center, like a pendulum whose soft tip drags along the ground. These are new nearly vertical views, with natural foreshortening. TOP row three frames: Column one, the plume extends diagonally from upper left toward lower right resting briefly on its long lower edge, its fluffy pointed end trailing on the floor to the right. Column two a less diagonal hanging plume, slightly curved to the right, brushing the floor with the tip on its right. Column three hanging vertically from the top, fat and round, lower tuft sweeps softly to the right from momentum. BOTTOM row three frames: Column one hanging straight down, broad lower part, tuft pressed flat on floor. Column two hanging down at an angle to the LEFT, narrow base at upper right, with just the very end of its tip still dragging toward screen right in a slight S-curve. Column three sweeps outward at the same diagonal as top left sprite but in the opposite direction, base upper right, tip running along the ground on LEFT. Keep all sprites separate. Arrange 3 across, 2 down, true alpha transparency. Pixelated like 20 by 18 pixel retro game artwork. No glow.

#### 바닥을 쓸어 내리는 동작 제작 프롬프트

내장 이미지 생성 도구에 기존 꼬리 원본을 참조 이미지로 전달했다.

Edit this 3-column x 2-row pixel-art FOX TAIL LAYER SHEET, re-posing its six tails to move DOWN to brush against the ground. Keep only the six isolated tails on genuine transparent alpha background. Same crisp dark eggplant 1 pixel perimeter, soft white upper fur, pale lavender underside with blocky white tufts, compact plump fox shape. New direction is DOWN AND TO THE RIGHT from attachment point, with the tail TIP brushing horizontally along the ground near the bottom right. Rump attachment is the plain short narrow LEFT end of the plume, exactly the same position in all six frames. All six hold the same volume. This sheet is the lowering part of the motion, starting horizontal then curving down. The bottom row must be a pronounced downward arc from the top-left to the lower-right, low and trailing at ground level.
Three equal columns, two equal rows. One separate entire tail per cell with wide empty gutters. Reading order:
1. Extends horizontally RIGHT, tip at same height as base. 
2. Gently dipping 10 degrees DOWN to the right, tip just below the base. 
3. Sloping 20 degrees DOWN, distal portion rounds out trailing right.
4. ROOT AT UPPER LEFT, sloping 30 degrees DOWN toward lower right, tip trailing horizontally as it barely grazes the floor.
5. ROOT AT UPPER LEFT, hanging down 45 degrees, fluffy fur and the tip flatten gently against an invisible floor along the bottom RIGHT.
6. ROOT AT UPPER LEFT, drapes DOWN in a relaxed curve, tip sweeps across floor toward right along a flattened horizontal bottom edge. Maximum droop. The tip is always lower than base in poses 2 through 6. All tails cleanly isolated, only the actual pixels of each tail. No background, no ground line, no shadow, no additional objects, words, symbols or numbers. No person and no body. No upturned poses. The tail fur color stays consistent between poses.

#### 꼬리 레이어 제작 프롬프트

내장 이미지 생성 도구에 단비의 정지 자세 앞·뒤 두 장을 참조 이미지로 전달했다.

A game asset animation component sheet made for the two supplied tiny white-fox pixel sprites. The reference images show the player from front and back with one small fluffy white fox tail at the lower right. Draw ONLY that fluffy white fox TAIL, detached for use as an animated sprite layer. The exact same tail in six closely related key poses of a small flick. No person, no clothing, no body, no ears, no other elements. Genuine transparent background, no ground, no numbers, text, grid or shadow.
Use an evenly spaced THREE-column TWO-row sprite sheet. Six separate whole tails with generous empty gutters. Same mass, same length, same lighting, same attachment point on the left of every cell. Each tail is a small plump teardrop plume tapering at its slightly hooked tip. The ROOT of each is at lower LEFT, extending to the RIGHT, curling UP at the tip. No tail points left or downward. Preserve the reference palette: dark single-pixel eggplant outer contour all around, warm white top side and center stripe made of bold angular fur clusters, subtle icy light lavender at the tip and light lavender shadow underneath, no bands, no gradients. Build each shape in a low-resolution sprite style, like 17 by 17 large square pixel clusters, with minimal detail and very clean stepped silhouette.
READING ORDER from top left to bottom right forms a single continuous sweep from a low pose to upright. TOP row: (1) extended almost horizontally towards the right, its tip still a little lifted. (2) same plume tipped up 20 degrees above horizontal. (3) still the same plume, curled up by 35 degrees. BOTTOM row: (4) tail curled up by 50 degrees, matching the reference at rest. (5) slightly more vertical and curled back up at 65 degrees. (6) perked up, close to vertical at 78 degrees, its little tip curved inward toward the left. Each tail must be visibly different in how far it is raised, with a smooth progression between them. Every tail fluffy, short and compact, full shape contained in its cell, keeping a consistent size.
