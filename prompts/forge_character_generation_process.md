# 캐릭터 이미지 생성 작업 프로세스 (Pixel Party XL + Diffusers 서버)

이 문서는 GPT가 `map_tool`의 캐릭터 이미지를 만들 때 따라야 하는 **현재 검증된 절차**를 정리한 인수인계 문서다.
2026-12-07 기준으로 실제 실행해 확인한 내용만 적었다. 확인하지 못한 것은 "미검증"이라고 표시했다.

관련 문서:

- `prompts/forge_asset_workflow.md`: 타일·맵 리소스 작업 규칙 (승인·백업 규칙은 이 문서가 기준)
- `prompts/forge_pixel_art_generation_prompt.md`: 초기 방향 문서. 모델 설정이 이 문서와 다르면 **이 문서가 우선**한다.
- `prompts/forge_chapter1_villager_character_prompts.md`: Chapter 1 마을 주민 프롬프트 원문
- `resources/characters/character_style_guide.md`: 캐릭터 비율과 스타일 기준
- `tools/forge/diffusers_api/README.md`: 서버 설치·모델 파일 안내

---

## 1. 한눈에 보는 구조

```
GPT
 ├─ 작업 JSON 작성        tools/forge/jobs/*.json
 ├─ 스크립트 실행          tools/forge/*.py
 │     │
 │     └─ HTTP ──▶ Diffusers 서버 (127.0.0.1:7861)  ← Pixel Party XL UNet + SDXL base + fp16 VAE
 │                    ▲
 │                    └ Forge WebUI(7860)와는 별개 프로세스. 같은 GPU를 쓰므로 동시에 켜지 않는다.
 ├─ Forge 후보 비교 → 사용자 기본 후보 선택
 ├─ 내장 이미지 편집 → 정면 보정·후면·오른쪽 측면 최종화
 └─ 로컬 후처리 → 왼쪽 반전·64×64 정규화·걷기 시트 → (사용자 승인) → resources/characters/ 등록
```

- 이미지를 만드는 엔진은 **Forge WebUI가 아니라 `tools/forge/diffusers_api/server.py`** 다. Forge/A1111의 `/sdapi/v1/*` 모양만 흉내 낸다.
- 모델: SDXL 1.0 base의 텍스트 인코더·구조 + **Pixel Party XL의 UNet** + fp16 수정 VAE.
- Forge/Diffusers는 콘셉트와 정면 후보 탐색에 사용하고, 승인 후보의 최종 품질과 방향 이미지는 내장 이미지 편집으로 보완한다.
- 안전 규칙: **사용자 승인 전에는 `resources/`를 바꾸지 않는다.** Forge 결과는 `tools/forge/out/`에, 내장 이미지 편집 결과는 기본 생성 폴더 또는 승인 대기 폴더에만 둔다.

---

## 2. 환경

| 항목 | 값 |
|---|---|
| 프로젝트 루트 | `C:\projects\practice\map_tool` |
| GPU | RTX 4060 Laptop, VRAM 8GB (`enable_model_cpu_offload` 사용) |
| Forge 설치 루트 (`forgeRoot`) | `C:\projects\webui_forge_cu121_torch231`. `tools/forge/forge.config`(JSON)에서 읽는다. 우선순위는 환경 변수(`FORGE_ROOT`) > `forge.config` > 기본값 |
| 모델 폴더 (`diffuserDir`) | `<forgeRoot>\diffUser\`. 같은 `forge.config`에서 읽는다. 환경 변수는 `DIFFUSER_DIR` |
| 모델 파일 | `sd_xl_base_1.0.safetensors`(6.9GB), `diffusion_pytorch_model.safetensors`(Pixel Party UNet 5.1GB), `sdxl.vae.safetensors`(335MB). 서버는 UNet 파일을 `diffUser`에서 직접 읽는다. 복사본은 없다 |
| UNet 구조 파일 (`unetConfig`) | `tools/forge/diffusers_api/pixel_party_unet/config.json`. `forge.config`에서 바꿀 수 있다. 가중치에는 구조 정보가 없어서 이 파일이 반드시 있어야 한다 |
| 서버 실행 파이썬 | Forge venv: `<forgeRoot>\webui\venv\Scripts\python.exe` (Python 3.10) |
| 스크립트 실행 파이썬 | 시스템 Python 3.9.0 |
| 시스템 Python에 설치한 패키지 | `pillow`, `rembg`, `onnxruntime` |
| 배경 제거 모델 | `<diffuserDir>\u2net.onnx` (176MB). `pixel_party_postprocess.py`가 `U2NET_HOME`을 `diffUser`로 잡는다. 파일이 없으면 rembg가 이 폴더에 자동으로 받는다 |

주의:

- `tools/`와 `resources/`는 `.gitignore`에 들어 있어 **git으로 동기화되지 않는다.** 다른 PC에서 작업하려면 따로 옮기고, 시스템 Python 패키지도 다시 설치해야 한다.
- 검색 도구(Grep 등)가 `.gitignore`를 따라 `tools/`를 건너뛴다. `tools/` 안을 검색할 때는 셸의 `grep -rn`을 쓴다.
- 모델 파일을 자동으로 내려받거나 교체하지 않는다. 필요하면 이름·크기·라이선스를 사용자에게 알리고 사용자가 설치한다.

### 2.1 최근 변경 (2026-12-07)

GPT가 알아야 할 변경 사항이다. 이미지 생성 절차(섹션 5)와 API 사용법은 그대로다.

1. **경로 설정 파일:** 이 PC의 경로는 `tools/forge/forge.config`(JSON)에 있다. 키는 `forgeRoot`, `diffuserDir`, `unetConfig`다. 우선순위는 환경 변수 > `forge.config` > 기본값이다. 경로를 하드코딩하지 않는다.
2. **UNet 복사본 제거:** `tools/forge/diffusers_api/pixel_party_unet/local_model/`(약 5GB)은 더 이상 만들지 않는다. 서버는 `diffUser`의 원본을 직접 읽는다. 이 폴더가 없어도 서버는 정상이다.
3. **후처리 배경 제거 모델:** `u2net.onnx`는 `diffUser`에 있다. `pixel_party_postprocess.py`가 `U2NET_HOME`을 이 폴더로 잡는다.
4. **이전 결과물 삭제:** 2026-12-07에 `tools/forge/out/`의 `characters`, `diffusers`, `approval`을 지웠다. 현재 `out/diffusers/`에 보이는 파일은 이후 생성 결과다.
5. **서버 재시작:** 1~4번 중 로더 변경 후 서버를 재시작해 1024px txt2img 테스트가 정상 동작했다. 그 뒤에 `unetConfig` 설정 키를 추가했고, 실행 중인 서버는 이 변경 전 코드다. 기본 경로가 같아 동작은 같지만, 적용하려면 한 번 재시작한다(3.2).

---

## 3. 서버 다루기

### 3.1 시작

```powershell
# 프로젝트 루트에서. 별도 창으로 띄우면 로그를 볼 수 있다.
Start-Process powershell -WorkingDirectory 'C:\projects\practice\map_tool' `
  -ArgumentList '-NoExit','-ExecutionPolicy','Bypass','-File','.\tools\forge\diffusers_api\run_server.ps1'
```

- 시작할 때 모델 약 12GB를 올린다. 이 PC에서는 몇 분 안에 `ready`가 된다.
- 준비 확인: `curl http://127.0.0.1:7861/health` → `"status":"ready"`, `"cuda":true`
- **Forge WebUI(7860)가 켜져 있으면 먼저 끈다.** 8GB VRAM으로 둘을 같이 쓰지 않는다.

### 3.2 재시작 (코드를 고쳤을 때 필수)

실행 중인 서버는 옛 코드를 메모리에 들고 있다. `server.py`를 고치면 반드시 재시작한다.

```bash
PID=$(netstat -ano | grep ":7861" | grep LISTENING | awk '{print $5}' | head -1)
taskkill //PID $PID //F
# 이후 3.1의 시작 명령을 다시 실행하고 /health 가 ready 가 될 때까지 기다린다.
```

### 3.3 엔드포인트

| 메서드 | 경로 | 설명 |
|---|---|---|
| GET | `/health` | 상태 확인 |
| GET | `/sdapi/v1/sd-models` | 현재 모델 한 개 반환 (run_job.py가 연결 확인에 사용) |
| POST | `/sdapi/v1/txt2img` | 텍스트로 생성 |
| POST | `/sdapi/v1/img2img` | 기존 이미지를 바탕으로 변형 (`init_images`, `denoising_strength`) |

공통 제한: 너비·높이는 64~1024이고 8의 배수, `steps` 1~80, `batch_size × n_iter`는 최대 4. img2img의 `denoising_strength`는 0.05~1.0.
서버는 결과를 `tools/forge/out/diffusers/`에도 저장한다(파일명 `pixel_party_*.png`, img2img는 `pixel_party_i2i_*.png`).

---

## 4. 스크립트 역할

모두 `tools/forge/` 아래에 있다.

| 파일 | 역할 |
|---|---|
| `run_job.py` | 작업 JSON 한 개를 서버로 보냄. `mode`가 `txt2img` 또는 `img2img`. `--dry-run` 지원 |
| `pixel_party_candidates.py` | 주민 job들 × 시드들을 txt2img 1024로 생성 → 후처리 → 비교 시트 |
| `pixel_party_postprocess.py` | 1024 결과 → 배경 제거 → 흰 번짐 제거 → 64×64 → 외곽선 |
| `npc_frames.py` | 구형 방향·걷기 img2img 실험 도구. 정면 고착과 배경 생성 문제로 기본 경로에서는 사용하지 않음 |
| `character_candidates.py` | **구버전.** Forge WebUI(7860, Animagine)용. 흰 배경 flood-fill 방식. 새 작업에는 쓰지 않는다 |

작업 JSON 예시는 `tools/forge/jobs/pixel_party_ch1_villager_*.json`을 따른다.

---

## 5. 표준 작업 순서

### 5.1 후보 만들기 (txt2img)

1. 대상·크기·투명 배경 여부를 정리하고, 스타일 가이드와 기존 스프라이트를 확인한다.
2. 서버가 `ready`인지 확인한다.
3. `tools/forge/jobs/`에 job JSON을 만든다. 프롬프트는 `forge_chapter1_villager_character_prompts.md`의 영문 문구를 쓴다.
4. dry-run으로 확인한다.

   ```bash
   python tools/forge/pixel_party_candidates.py tools/forge/jobs/<job>.json --seeds 1001 1002 --dry-run
   ```

5. 실제 생성. 1024×1024 한 장에 약 35초.

   ```bash
   python tools/forge/pixel_party_candidates.py tools/forge/jobs/<job>.json --seeds 1001 1002
   ```

6. 비교 시트(`tools/forge/out/characters/pixel_party/comparison.png`)를 보고 후보를 평가한다. 모든 원본을 대화에 올리지 말고 시트 한 장만 본다.
7. 쓸 만한 후보를 `tools/forge/out/characters/approval/`에 복사하고, 사용자에게 승인을 요청한다.

### 5.2 승인 후보 최종 보정과 방향 이미지

1. 사용자가 Forge 정면 후보 한 장을 선택한다.
2. 내장 이미지 편집으로 정면의 검은 얼룩, 배경, 윤곽과 팔레트를 한 번 보정한다.
3. 보정된 정면을 정체성 참고 이미지로 사용해 후면과 오른쪽 측면을 각각 한 번 생성한다.
4. 왼쪽은 오른쪽 이미지를 좌우 반전해 만든다.
5. 네 방향 모두 최대 56×60 안에 맞추고, 발 위치를 62행으로 통일한 64×64 RGBA 이미지로 정규화한다.
6. 방향별 걷기 시트는 256×64로 만들며, 우선 로컬 픽셀 변형을 사용한다. 고품질 동작 생성이 꼭 필요한 경우에만 추가 이미지 편집을 사용한다.
7. 내부 순수 검은 픽셀, 반투명 테두리, 방향별 축척 차이와 의상 불일치를 검사한다.

`npc_frames.py`의 방향 전환 img2img는 정면 고착과 배경 생성 문제가 확인되어 기본 경로로 사용하지 않는다.

### 5.3 승인과 등록

1. 사용자가 후보를 고르고 **명시적으로 승인**한다.
2. 등록 방법은 7절을 따른다. 등록 전에 `character_info.json`을 백업한다.
3. 최종 검증 후 Forge 후보, 비교 프리뷰, 내장 편집 중간 원본과 승인용 복사본을 삭제하고 실제 사용 이미지와 필요한 JSON만 남긴다.
4. 결과를 보고한다: Forge 후보 설정, 내장 편집 사용 횟수, 파일 경로, 검증 결과와 남은 문제.

---

## 6. 이미지 규격과 후처리 값

| 항목 | 값 | 근거 |
|---|---|---|
| 프레임 | 64×64 | `character_info.json`의 `frameWidth/Height` |
| 캐릭터 높이 | 60px | 기존 스프라이트 점유 영역 (위 3px ~ 아래 63px) |
| 발 위치 | 아래에서 62번째 줄 (`BOTTOM_ROW = 62`) | 기존 스프라이트와 동일 |
| 최대 너비 | 56px | |
| 걷기 시트 | 가로 4프레임, 256×64 | `frames: 4`, `fps: 8` |
| 생성 해상도 | **1024×1024** | 7절 교훈 참고 |
| 배경 | 흰색으로 생성 후 rembg로 제거 | 7절 교훈 참고 |
| 축소 방식 | BOX 평균 후 알파를 128 기준으로 이진화 | 부드러운 가장자리를 없애기 위함 |
| 흰 번짐 제거 | 투명 영역에서 30px 이내의 흰색 계열 픽셀을 지움 (`HALO_REACH`) | 눈 흰자는 지워지지 않음을 확인 |
| 외곽선 | 1px, 색 `(40, 26, 28)` | 기존 서문지기 스프라이트가 짙은 외곽선을 가짐 |

기존 `00000002` 스프라이트는 부드러운 축소를 썼지만, 새 후처리는 BOX + 알파 이진화 + 외곽선을 쓴다. 두 방식이 섞인 상태이므로 같은 화면에 놓고 비교할 때 질감 차이가 보일 수 있다.

---

## 7. 검증된 교훈

### 지켜야 할 것

1. **128×128로 생성하지 않는다.** 이 모델은 128px에서 색 얼룩 노이즈만 나온다. 512는 사람은 나오지만 장면 전체를 그린다. **1024가 기준**이다.
2. **프롬프트의 `transparent background`는 `plain solid white background`로 바꾼다.** Stable Diffusion은 투명 배경을 만들지 못한다. `pixel_party_candidates.py`가 자동으로 바꾼다.
3. 흰 배경을 요청해도 **모델이 따르지 않을 때가 있다.** 이를 대비해 배경 제거는 flood-fill이 아니라 rembg를 쓴다.
4. 후보는 **시드 여러 개**를 만든다. 같은 프롬프트에서도 성공률이 절반 정도였다(6장 중 3장 사용 가능).
5. 같은 시드·같은 프롬프트면 같은 결과가 나온다. 괜찮은 후보는 시드를 기록해 둔다.
6. 서버 코드를 고치면 재시작한다(3.2).

### 실패한 방식 (반복하지 말 것)

| 시도 | 결과 | 비고 |
|---|---|---|
| 1024에서 캐릭터만 요청 | 선반·장식장 같은 **장면이 생성되는 경우** 있음 (6장 중 2장) | 부정 프롬프트에 `room, furniture, shelves, cabinet, scene, background objects`를 넣으면 줄어들 것으로 보이나 **미검증** |
| img2img로 정면 → 뒷모습·옆모습 | 모델이 정면을 유지하고 배경에 선반을 그림. 배경 제거가 몸을 같이 잘라내 **머리만 남음** | strength 0.6에서 실패. 방향 전환은 현재 파이프라인으로 불가 |
| img2img strength 0.3으로 걷기 프레임 | 정면은 거의 정지 상태, 다리가 가늘게 나오는 경우도 있음 | 포즈 제어(ControlNet 등)가 없어서 동작 차이를 보장할 수 없음 |
| Animagine XL로 픽셀 스프라이트 | 색이 탁하고 윤곽이 약함 | 픽셀 작업의 기본 모델로 쓰지 않는다 |
| 로드된 UNet 파일만 체크포인트 폴더에 넣기 | 텍스트 인코더·VAE가 없어 사용 불가 | 서버가 base 체크포인트와 조합해서 해결 |

### 후처리에서 확인된 것

- 외곽선과 흰 번짐 제거를 넣자 기존 스프라이트와 비슷한 외곽선 느낌이 나왔다.
- 캐릭터 폭은 기존 서문지기(약 37px)보다 좁게(등록된 두 주민은 19~23px, 테스트 후보는 26px) 나온다. 체형 비율은 모델이 정하므로 후처리로 맞추지 않는다.

---

## 8. 현재 상태 (2026-12-07)

- 2026-12-07에 `tools/forge/out/`의 `characters/`, `diffusers/`, `approval/`, `diagnostic_img2img.png`를 모두 삭제했다. 이전 후보와 승인본은 더 이상 없다. `tools/forge/out/guides/`는 이번 작업과 무관해 남겼다.
- 아래 표는 `resources/characters/`에 이미 등록된 상태다. 등록 데이터는 그대로 두었다.
- 이미지는 처음부터 다시 생성한다. 기존 등록(`00000003`, `00000004`)을 새 결과로 덮어쓰기 전에는 반드시 사용자 승인을 받는다.

| 캐릭터 | ID | 상태 |
|---|---|---|
| 마을 여성 주민 01 | `00000003` | 등록 완료. 정면 idle + 정면 walk. 걷기는 치마가 빠지고 다리가 가늘게 나와 품질 낮음 |
| 마을 여성 주민 02 | `00000004` | 등록 완료. 정면 idle + 정면 walk. 걷기는 프레임 차이가 거의 없음 |
| 마을 남성 주민 01 | 미등록 | 승인 후보 없음. 6장 중 한 장은 장면, 한 장은 여성처럼 보임. 재생성 필요 |

남은 일:

1. 남성 주민 재생성 (부정 프롬프트에 장면 요소 추가, 시드 추가)
2. 뒷모습·옆모습 프레임 확보 (현재 파이프라인으로 불가. 수작업 보완이나 다른 방식 필요)
3. 걷기 품질 개선
4. 맵 배치 (`resources/maps/world/character_placements.json`)와 대사 연결 (`dialogueSetId`)
5. 게임 실행으로 로딩 확인 (아직 C++ 빌드·실행으로 확인하지 않음)

---

## 9. 리소스 등록 방법

### 9.1 구조

```
resources/characters/
  character_info.json          ← 색인 (여기에 항목 추가)
  <8자리 숫자 ID>/
    character.json             ← 정의
    sprites/idle/<방향>.png    ← 64×64
    sprites/walk/<방향>.png    ← 256×64 (4프레임)
```

- ID는 **숫자만으로 된 8자리 문자열**이어야 하고 중복되면 안 된다. 다음 빈 번호를 쓴다(현재 `00000005`부터 사용 가능).
- 프롬프트 문서의 `ch1_villager_woman_01` 같은 이름은 작업 이름이며 캐릭터 ID가 아니다.

### 9.2 `character.json`

`00000002/character.json`을 그대로 본뜬다. 필드: `id`, `name`, `defaultState`(`idle`), `defaultDirection`(`down`), `anchor [32, 60]`, `collisionRadius 14.4`, `move {speed 1, radius 5}`, `animations`.

애니메이션 항목:

- idle: `frames 1`, `fps 0`, `loop true`
- walk: `frames 4`, `fps 8`, `loop true`
- 이미지 크기는 `64 × frames`, `64`와 같아야 한다.

### 9.3 방향 이미지가 없을 때 (중요)

게임은 `Character::animation(pose, facing)`에서 해당 조합이 없으면 **오류를 내고 멈춘다.** 대화 중 NPC가 주인공을 향하는 기능이 방향을 요청하기 때문에, 방향이 비어 있으면 위험하다.

그래서 임시로 `up`, `left`, `right` 항목이 **정면(`down`) 이미지 파일을 가리키게** 한다. 오류는 피하지만 NPC가 방향을 바꾸지 않는다. 실제 방향 이미지가 생기면 해당 항목의 `image`만 바꾸면 된다.

### 9.4 등록 절차

1. `resources/characters/backups/<작업이름>_<날짜>/`에 `character_info.json`을 복사해 백업한다.
2. 새 ID 폴더와 `character.json`, 스프라이트를 만든다.
3. `character_info.json`의 `characters` 배열 끝에 `{id, name, definition}`을 추가한다.
4. 검증한다: JSON 문법, `definition` 경로, 모든 `image` 파일 존재, 이미지 크기가 `64 × frames`와 같은지, 기존 캐릭터가 그대로인지.
5. C++ 코드는 사용자가 따로 허용하기 전에는 바꾸지 않는다.

---

## 10. 문제 해결

| 증상 | 원인 / 해결 |
|---|---|
| `Cannot reach Forge API` | 서버가 꺼져 있다. 3.1로 시작하고 `/health`를 확인한다. |
| 서버가 시작 중 멈춤 (`FileNotFoundError`) | 모델 파일 경로 확인. `diffUser` 폴더에 3개 파일이 있어야 한다. VAE가 없으면 `server.py`가 안내 메시지를 낸다. |
| 결과가 색 얼룩 노이즈 | 해상도가 너무 작다. 1024로 올린다. |
| 캐릭터 대신 선반·방이 나옴 | 시드를 바꾸고 부정 프롬프트에 장면 요소를 추가한다. |
| 배경 제거 후 몸 일부가 사라짐 | 배경에 물체가 있어서 rembg가 몸과 같이 잘랐다. 원본에서 배경이 깨끗한지 먼저 본다. |
| 머리 주변에 흰 테두리가 남음 | `pixel_party_postprocess.py`의 `HALO_REACH`를 조정한다(현재 30). |
| `HTTP 400 ... width/height` | 64~1024, 8의 배수인지 확인한다. |
| 서버 출력이 `tools\tools\...`에 저장됨 | 옛 버그(`ROOT`가 `parents[2]`). 수정했으므로 서버를 재시작한다. |
| 생성이 너무 느림 | 1024 한 장이 약 35~45초다. 정상이다. 한 번에 한 장씩 보낸다. |

---

## 11. 보고 형식

작업이 끝나면 아래만 간단히 보고한다.

- 사용 모델과 해상도, 시드
- 결과 파일 경로와 비교 시트 경로
- 후보별 한 줄 평가 (사용 가능 / 약함 / 실패와 이유)
- `resources/`를 건드렸는지 여부
- 남은 문제와 사용자에게 필요한 결정
