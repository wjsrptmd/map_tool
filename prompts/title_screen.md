# 별의 마녀 루나

![게임 시작 화면](../tmp/story-preview/title.png)

[8초 미리보기 영상 · 60fps](../tmp/story-preview/luna-title-settings.mp4) · [한국어 화면](../tmp/story-preview/title_ko.png) · [영어 화면](../tmp/story-preview/title_en.png) · [시작 화면 조작](code.md#시작-화면) · [리소스 규격](resources.md#시작-화면)

루나가 손 위에 떠 있는 금빛 별을 바라본다. 제목은 **별의 마녀 루나**로 표기한다. 한국어 로고는 첫 줄에 ‘별의 마녀’, 둘째 줄에 ‘루나’를 배치했다. 영어 로고는 첫 줄에 ‘Luna,’, 둘째 줄에 ‘the Star Witch’를 배치했다. 두 언어 모두 루나의 이름을 크게 쓰고 금빛 궤도와 초승달, 별을 둘렀다. 글자 아래 버튼은 불러오기, 새로시작, 환경 설정, 종료하기 순서다. [환경 설정](../tmp/story-preview/title_settings.png)에서는 필드와 같은 배경 밝기, 언어, 화면 모드를 조절할 수 있다. [전체화면으로 전환한 모습](../tmp/story-preview/title_fullscreen.png)

## 애니메이션 설정

[1장 설정](../resources/ui/title_scene.json)의 기본값은 `periodSeconds` 8과 `star.enabled` true다. 한 주기에 별의 상하 운동과 호흡이 두 번씩 반복된다. 눈 깜빡임은 `blink.phases`로 정해 주기의 20%와 78.5% 지점에서 시작한다. 한 번 눈을 감았다 뜨는 시간은 0.19초로 유지된다.

별을 숨길 때는 `star.enabled`만 `false`로 바꾼다. [별을 숨긴 모습](../tmp/story-preview/title_no_star.png) · [설정 예시와 호환 규칙](resources.md#시작-화면-애니메이션)

## 그림과 움직임

- 내장 이미지 생성 도구로 [처음 만든 그림](../chapter1/title_source.png)에서 발사 궤적을 지우고 [루나의 자세와 시선](../chapter1/title_pose.png)을 바꿨다. 이 그림을 바탕으로 [배경](../resources/ui/title.png)과 [투명한 루나 레이어](../resources/ui/title_actor.png)를 따로 생성했다. [한글 로고](../resources/ui/title_logo_ko.png)와 [영문 로고](../resources/ui/title_logo_en.png)는 모두 1774×887 크기의 투명 PNG다. 언어를 바꾸면 로고의 중심과 배율, 장면의 재생 시간을 유지한다.
- [TitleScene](../src/ui/TitleScene.cpp)이 [움직임 설정](../resources/ui/title_scene.json)을 읽어 8초 주기로 장면을 그린다. 별은 손 위에서 4초에 한 번씩 오르내린다. 배경 픽셀 기준 중심은 (946, 246), 반지름은 49, 상하 이동 폭은 중심에서 각각 12다. 손바닥의 반사광과 별 주위의 작은 빛도 함께 변한다.
- 내장 이미지 생성 도구로 루나가 [눈을 반쯤 감은 모습](../resources/ui/title_blink_half.png)과 [눈을 감은 모습](../resources/ui/title_blink_closed.png)을 만들었다. 게임에서 두 눈 주변만 사용한다. 시작 후 1.60초와 6.28초에 한 번씩 깜빡인다. 처음 45밀리초 동안 반쯤 감고, 70밀리초 동안 완전히 감은 다음, 75밀리초 동안 반쯤 뜨고 원래 시선으로 돌아간다.
- 양쪽 어깨와 옷깃이 8초 동안 두 번 오르내린다. 들숨은 날숨보다 짧고, 어깨가 올라가는 높이는 원본 기준 최대 5.5픽셀이다. 턱과 손목, 허리에 가까워질수록 움직임이 줄어든다.
- 옆머리, 뒷머리, 리본과 망토 양쪽의 흔들림을 키우고 아래 옷자락도 움직이도록 했다. 꼬리는 기존처럼 부드럽게 흔들린다. 로고와 버튼은 별도 레이어로 그려 입력 위치를 유지한다.
- [1장 설치 코드](../chapter1/install.py)의 `setup_ui()`가 배경, 인물, 눈 표정 두 장, 한글·영문 로고, 설정 파일을 `chapter1/`에서 `resources/ui/`로 복사한다. 실행 파일을 배포할 때는 게임 리소스와 다국어 문구도 함께 포함한다.
- `--demo-self-test`를 실행하면 `tmp/story-preview/` 아래에 기본 화면 `title.png`, 별을 켠 경우 주기의 1/8 지점인 최저 위치 `title_low.png`와 3/8 지점인 최고 위치 `title_high.png`, 반쯤 감은 눈 `title_half.png`, 감은 눈 `title_blink.png`, 불러오기 목록 `title_load.png`, 환경 설정 `title_settings.png`, 전체화면 `title_fullscreen.png`, 다른 언어로 전환한 화면 `title_translated.png`가 저장된다.

## 내장 이미지 생성 도구에 사용한 프롬프트

### 눈을 감은 모습

[눈을 뜬 원본](../resources/ui/title_actor.png)을 참고했다.

```text
Use case: precise-edit. Make one surgical expression edit to the provided transparent PNG animation cel. Close BOTH of Luna's eyes, fully shut, at the relaxed midpoint of a normal blink. Draw lovely, delicate dark tapering upper lashes resting on the lower lids, in a very gentle downward curve along the lower eye line, with a faint warm peach eyelid crease and soft natural eyelid skin above it. Completely cover the blue irises. Keep her eyebrows, expression, open smiling mouth, head tilt, bangs, ears, entire rest of face, body, cape, hand, hair and everything else exactly identical. Keep the beautiful fine anime linework, existing warm light, skin shading and rich colors. THIS IS A REGISTERED ANIMATION CEL: preserve exact 16:9 canvas, pixel positions, scale and framing of the existing character on the right, fully transparent empty area on the left. Absolutely no cropping, no shifting, no recentering, no other variations. Single character in identical pose, eyes closed. Preserve alpha transparency. No new objects, letters or background.
```

### 눈을 반쯤 감은 모습

[눈을 뜬 원본](../resources/ui/title_actor.png)과 [눈을 감은 그림](../resources/ui/title_blink_closed.png)을 순서대로 참고했다.

```text
Use case: precise-edit. Create a single registered in-between animation cel for a quick eye blink, between the two supplied cels. First picture is the cel to edit, second is reference only for the closed lash line. Exactly ONE girl. Change ONLY the eyes of the FIRST picture: lower both upper eyelids halfway over the blue irises to the middle of the blink. The blue irises must both still be partially visible as a narrow blue strip beneath the lowered dark lashes. Each eye is half-open, upper lash line almost horizontal, tipped outwards. Both pupils are still looking up and to our left as in picture 1. Keep her sweet smiling mouth, eyebrows, face shape, exact position, angle, skin tone, bangs and lighting unchanged. Preserve all original lines and colors everywhere else, including her entire original posture and outfit, hair, ears, ribbon, hand, cape and tail. The original wide 16:9 canvas, transparent background and exact placement on the right must match the input. Do not zoom or move her. No text, no additional elements, no objects in hand. A single cel with eyes HALF CLOSED, do not show multiple stages.
```

### 자세와 시선

```text
Use case: precise-edit. Edit the supplied 16:9 hand-painted anime fantasy game key art in place as an animation background plate. Keep the same cinematic composition, scale, beautiful luminous anime paintwork, silver-haired fox girl Luna, proportions, embroidered cape and ribbons, landscape, colors, clean deep-blue empty left sky, and canvas ratio. Two surgical changes:
1. Completely remove the flying golden star and its long diagonal shooting trail and the golden dust, filling in that area with seamlessly painted blue sky, natural tiny distant stars and soft clouds. There must be NO magic object or line in the sky. The floating star will be composited separately by the game engine. Preserve warm golden reflected light on the fingers and face. Leave a gap of clear blue sky directly above her palm.
2. Luna now gently holds her arm out with palm cupped UPWARD as though levitating something just over it. Her relaxed upturned palm is at x=56%, y=40%. Her luminous blue eyes, both pupils and turned three-quarter profile face are very clearly looking a little up and LEFT, directly at the empty point a hand's breadth vertically above her open palm (x=56%, y=26% of frame), with wonder, a tender slight smile. Show the natural anatomy of one hand, five graceful fingers. The silver hair, blue ribbon tails and trailing hems of her blue cape are blowing slightly toward the right. Preserve the open dark blue space in the left 40% for the game UI. No typography, letters, watermark, graphics or UI. Do not put any star or object in or over her hand in this layer. Keep the original fine, crisp linework and lush painted clouds.
```

### 배경

```text
Use case: precise-edit. Produce the clean landscape-only background plate of the supplied widescreen 16:9 illustrated anime RPG art. Remove the girl entirely including all her hand, ribbon, hair and clothing, bag and fluffy tail. Inpaint the exposed area with a continuous extension of the original clouds, glowing mountains, distant tiny village in the valley, flowers and foreground grassy slope. No people or creatures anywhere. This is for an animation. Keep the composition and sky exactly aligned, keep the low horizon, the distant village, the deep ultramarine blue-hour sky in the left and center, sweeping luminous cloud bank in the right, alpine grasses at the bottom right, warm river lights. Maintain the same level of detail, colors, contrast, gorgeous cinematic painterly evening atmosphere, without adding extra emphasis or focal points. Keep the left 44% quiet in deep blue. Only a few tiny distant pinpoints of white stars. No large stars, no sun or moon, no fireflies or trails, no sparkles, no magic, no UI, no text.
```

### 인물

```text
Use case: precise-edit, transparent cutout for a layered animation. Make a perfect alpha cutout of the silver-haired fox girl from this supplied illustration. Edit only the background. Preserve Luna 1:1 as drawn, her beautiful blue eyes and facial expression looking up-left slightly, outstretched empty palm, silver hair and fox ears, long streaming blue ribbon tails, detailed navy cape hems, satchel, white fox tail, existing warm gold evening rim lighting on her face and the palm of her hand, windblown locks and all of the existing paint colors. Leave her hand empty. Keep the same camera angle and exactly the same size and location relative to the original frame, without moving, recentering, cropping or redrawing the character. Keep the entire wide 16:9 canvas. Remove the landscape, sky, mountains, village, all grass and plants, clean transparent holes between hair strands and ribbons, leave the entire left side fully transparent with nothing there. Clean thin antialiased alpha edges, no outlines added, no matte or white halo. Completely transparent background. No text, no objects added, no star in her palm.
```

### 한글 로고

```text
Use case: logo-brand. Create a single gorgeous Korean fantasy game logotype with genuine alpha transparency. It is just lettering, delivered as a transparent PNG to be placed over a dark ultramarine evening sky in a professional illustrated JRPG. Landscape canvas, compact 2:1 width to height lettering, trim padding. Flawless Hangul calligraphy in exactly TWO centered lines. Top line reads exactly "별의 마녀" (four syllable blocks, with one word space). Lower line reads exactly "루나" (two syllable blocks). Combined title is "별의 마녀 루나". No other text or punctuation. Verify the Korean letterforms precisely: 별 의    마 녀  /  루 나.
Top row is elegant light ivory Korean brush serif with restrained golden edges, spaced apart, highly legible and about half the height of the lower row. Bottom "루나" is very large, graceful expressive cream-white calligraphy with pale honey-gold at the tips, refined ink stroke contrast, subtly rising swashes. Fine celestial ornament integrated into the lettering like an artist-designed masthead: very thin sweeping elliptical line curling around the lower brushstrokes, a tiny gold crescent and a few crisp small four-pointed diamond stars. A hint of indigo keyline just on the letterforms for readability. Delicate and magical, luminous flat 2D illustration. No bounding box, no plate or banner, no colored backdrop, no clouds or landscape, no character, no large star or badge, no diffuse mist, no Latin characters, no bevelled metal 3D extrusion, no drop-shadow block. Negative spaces between letters and strokes must be transparent. Render as isolated title artwork on transparent background.
```

### 영문 로고

[한글 로고 원본](../chapter1/title_logo_ko.png)을 내장 이미지 생성 도구로 편집해 [영문 로고](../chapter1/title_logo_en.png)를 만들었다. 투명 배경을 유지했다.

```text
Use case: text-localization. Image 1 is the edit target, the original transparent Korean logotype of our illustrated fantasy game. Make its exact official English counterpart as an isolated transparent PNG. Change only the lettering to English, keeping the same style, scale and delicate celestial effects.
Render ONLY these two centered lines, with these exact words and capitalization, no quotes:
Luna,
the Star Witch
The complete title is "Luna, the Star Witch". The top line “Luna,” is the large hero lettering with a graceful small comma, the second line “the Star Witch” is smaller, fully legible fantasy serif lettering about half as tall. The name must remain the large, expressive part just like 루나 in the source. Spell correctly. No Korean or other text.
Reproduce the source's distinctive luminous warm ivory-white brush calligraphy with flared pointed tips, pale honey-gold shading at stroke ends and a fine dark indigo ink outline for every letter. Natural sweeping, rhythmic Latin strokes. Preserve the very thin sweeping golden elliptical orbit curling around the lettering with its tiny gold crescent on the right and a few small four-pointed gold diamond stars. Keep the exact same delicate hand-illustrated flat 2D quality, no heavy outline, no bold drop shadow, no 3D metal or chunky bevels. Keep the landscape 2:1 ratio of the original image, optically center the lockup with a similar footprint (art about 80% canvas width by 86% height); no clipping, no large blank borders. Transparent alpha background including every gap between strokes and the spaces inside letters. No color field, no sky, no black fill, no checkerboard, no plaque, no character, no vignette, no fog, no added effects. For compositing over a dark blue starry sky.
```

### 첫 시안의 원본

```text
Use case: illustration-story. Create a finished widescreen 16:9 landscape illustration, 2048x1152, edge to edge key art for the opening screen of an original Korean fantasy adventure RPG. The provided pixel sprite is the character design reference for Luna only. Reinterpret her as a beautifully drawn, expressive anime storybook heroine in a lush hand-painted environment, not pixel art or a sprite. Preserve her silver-white bob with straight bangs, two white fox ears with peach interiors, glacial blue eyes, navy hair ribbon with a little silver four-point star clip, dark navy short cape with silver-blue trim and diamond clasp, blue tunic over cream sleeves, brown cross-body satchel, one fluffy white fox tail.
A low, cinematic angle on a windswept grassy ridge at blue hour. Luna is large on the RIGHT, waist to knees foreground, facing up and to the LEFT in three-quarter profile, eyes fixed on the sky in quiet amazement. Her silver hair and cape flutter to the right. One bare open palm reaches diagonally up-left, fingers gracefully foreshortened. She has just fired ONE distinct glowing golden FIVE-pointed star into the high sky. A long straight brilliant fine gold tail clearly connects her raised palm to the star far above it, a narrow stream of gold dust and sparks trailing back to the hand. Bright lemon center and amber edge. Light from it gilds her fingers, cheek and ears. No wand. The star is high near x=47%, y=17%, hand near x=61%, y=47%, face near x=77%, y=55%. Keep entire star and ear tips inside the frame.
Deep ultramarine velvet sky fading to turquoise and lilac at the low horizon, luminous banks of indigo clouds, distant layered mountains, a tiny village of amber window lights along a winding river in the valley below, fine wildflowers and windblown grass on the ridge. Luminous color, carefully composed shapes, delicate confident ink lines, expressive painted light and shadows, a tender sense of adventure. Keep the leftmost 35% in softly shaded, deep blue low-contrast sky with sparse stardust for UI that will be added in-engine. No text, no lettering, no logo, no buttons, no interface, no panels, no border, no other characters, no watermark.
```
