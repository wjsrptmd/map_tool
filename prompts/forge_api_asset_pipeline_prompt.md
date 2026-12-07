# Forge API 에셋 파이프라인 성공 케이스 프롬프트

이 문서는 map_tool 픽셀아트 타일 작업을 **Stable Diffusion WebUI Forge API**로 돌리기까지 성공한 구성을 나중에 GPT에게 그대로 알려주기 위한 기록이다.

역할 분담:

- GPT: job JSON(프롬프트/경로/설정) 작성·수정
- Forge: 실제 이미지 생성
- 로컬 스크립트: job JSON을 Forge API로 호출하고 결과 저장/타일 분할

사람이 Forge UI에 매번 설정을 손으로 넣지 않는 것이 목표다.

---

## 환경 (성공 시점)

- Forge 경로: `C:\projects\webui_forge_cu121_torch231\webui`
- 실행 파일: `webui-user.bat`
- Python: **3.10.6** (`C:\Program Files\Python310\python.exe`)
- GPU: RTX 4060 Laptop 8GB
- API URL: `http://127.0.0.1:7860`
- map_tool 러너: `tools/forge/run_job.py`
- 예시 job: `tools/forge/jobs/cliff_strip_001.json`

### `webui-user.bat` 필수 설정

```bat
set PYTHON="C:\Program Files\Python310\python.exe"
set GIT=
set VENV_DIR=
set COMMANDLINE_ARGS=--api
```

주의:

- `Program Files` 공백 때문에 **반드시 따옴표**가 필요하다.
- `--api` 없으면 `/sdapi/...`가 404가 난다.
- Python 3.9는 Forge 코드의 `str | None` 문법에서 바로 실패한다. **3.10 필수.**

### API 확인

```bash
curl http://127.0.0.1:7860/sdapi/v1/sd-models
```

모델 목록 JSON이 오면 API 준비 완료.

---

## 프로젝트 쪽 실행 방법

map_tool 루트에서:

```bash
python tools/forge/run_job.py tools/forge/jobs/cliff_strip_001.json --dry-run
python tools/forge/run_job.py tools/forge/jobs/cliff_strip_001.json
```

- `--dry-run`: 경로/설정만 출력
- 본실행: Forge `img2img` 호출 후 `tools/forge/out/`에 저장
- job에 `slice`가 있으면 48px 타일로 분할 (Pillow 필요: `pip install pillow`)

---

## 작업 1 성공 케이스: 1칸 절벽 스트립

### 목표

`cozy_forest` 톤에 맞는 **가로 1칸 높이 흙 절벽 스트립(384×48, 타일 8장)** 생성.

### 레퍼런스 파일

| 역할 | 경로 |
|---|---|
| img2img 본체(형태) | `resources/maps/images/cliffs/single_tile_horizontal_earth_cliff_strip.png` |
| 스타일 참고 | `resources/maps/images/cliffs/cliff_wall_south_0.png` |
| 스타일 참고 | `resources/maps/images/cozy_forest/grass_0.png` |
| 스타일 참고 | `resources/maps/images/cozy_forest/dirt_base.png` |

대체 본체: `resources/maps/images/cozy_forest/cliff_strip.png`

### 생성 설정

- 모드: img2img
- Width×Height: `384×48`
- Steps: `24`
- CFG: `6`
- Denoising: `0.40`
- Sampler: `Euler a`

### Positive prompt

```text
cozy forest top-down tileset, single tile high earth cliff strip, warm reddish brown dirt layers, small pebbles, thin green grass lip on top, dark stones along bottom edge, seamless horizontal 8-tile strip, hard pixel edges, match reference palette
```

### Negative prompt

```text
blur, antialiasing, soft gradient, photorealistic, deep multi-level cliff, long stairs, characters, text, watermark, neon, purple, broken tile seams
```

### ControlNet / IP-Adapter

Forge UI 기준:

- `ControlNet Integrated` → Unit 0/1/2
- Control Type: `IP-Adapter` 또는 `Reference`
- Unit 0: `cliff_wall_south_0.png`, weight `0.6`
- Unit 1: `grass_0.png`, weight `0.5`
- Unit 2: `dirt_base.png`, weight `0.5`

API job JSON에서는 `controlnet` 배열로 동일 정보를 넣는다.  
`module` / `model` 이름은 설치된 Forge 확장에 맞게 조정해야 한다.

### 결과 배치

1. 출력: `tools/forge/out/cliff_strip_001.png`
2. 48px씩 8장 분할
3. 최종 교체 대상: `resources/maps/images/cliffs/cliff_wall_south_0.png` ~ `_7.png`
4. 교체 전 `resources/maps/images/cliffs/backups/`에 백업

---

## GPT에게 시킬 때 규칙

1. Forge UI 클릭 가이드를 장황하게 쓰지 말고, **job JSON 수정/생성**을 우선한다.
2. 기존 cozy 타일 스타일을 깨지 말 것. 가능하면 `resources` 레퍼런스 경로를 job에 명시.
3. 타일 규격은 **48×48**, 절벽 스트립은 **384×48**.
4. Denoising은 기본 `0.35~0.45`. `0.6` 이상은 스타일이 쉽게 깨진다.
5. 코드/맵 로직보다 아트 리소스 파이프라인을 먼저 맞춘다.
6. 사용자가 “결과 확인” 전에는 `resources/maps/images/cliffs/` 실파일을 덮어쓰지 말고 `tools/forge/out/`에 둔다.

### GPT가 만들어야 할 job JSON 최소 스키마

```json
{
  "base_url": "http://127.0.0.1:7860",
  "init_image": "resources/...",
  "output_image": "tools/forge/out/....png",
  "prompt": "...",
  "negative_prompt": "...",
  "steps": 24,
  "cfg_scale": 6,
  "denoising_strength": 0.4,
  "width": 384,
  "height": 48,
  "sampler_name": "Euler a",
  "controlnet": [
    { "image": "resources/...", "weight": 0.6, "module": "...", "model": "..." }
  ],
  "slice": {
    "tile": 48,
    "out_dir": "tools/forge/out/...",
    "name_pattern": "cliff_wall_south_{index}.png"
  }
}
```

---

## 설치/기동 중 겪은 실패와 해결 (중요)

나중에 같은 오류가 나면 이 순서로 본다.

1. **Python 3.9 → `str | None` TypeError**  
   해결: Python 3.10.6 + `venv` 삭제 후 재생성. `PYTHON`을 3.10으로 고정.

2. **`Couldn't launch python` / `'C:\Program'은 ...`**  
   해결: `set PYTHON="C:\Program Files\Python310\python.exe"` (따옴표 포함)

3. **CLIP 설치 실패 (`No module named pkg_resources`)**  
   해결:
   ```bat
   venv\Scripts\python.exe -m pip install setuptools==69.5.1 wheel
   venv\Scripts\python.exe -m pip install https://github.com/openai/CLIP/archive/d50d76daa670286dd6cacf3bcd80b5e4823fc8e1.zip --prefer-binary --no-build-isolation
   ```

4. **torch 설치 WinError 5 (DLL 액세스 거부)**  
   원인: 이전 프로세스가 DLL 잠금.  
   해결: python 종료 → 부분 설치 제거 → torch/torchvision 재설치.

5. **`numpy.dtype size changed` / skimage 오류**  
   원인: numpy 1.x/2.x와 scikit-image 바이너리 불일치.  
   성공 조합:
   - `numpy==1.26.4`
   - `scikit-image==0.21.0`
   - `pillow==9.5.0`
   - 재설치 전 Forge/python 프로세스를 먼저 종료할 것.

6. **API 404**  
   해결: Forge를 `--api`로 재실행.

---

## 다음 작업 후보 (아직 자동화 job 미작성)

작업 1(절벽 스트립) 다음에 이어서 할 것:

1. 세로 램프 2×3 (`vertical_north_preview.png` 96×144)
2. 풀 버전 램프 (`grass_vertical_*`)
3. 맵에서 1칸 절벽+경사 조화 확인
4. 통과 후 필요 시 `resources` 실경로로 승격

스타일 기준 프리뷰:

- `resources/maps/world/chapter1/previews/0_2_cliff_earthen_ramp_preview.png`
- `resources/maps/world/chapter1/previews/current_one_tile_cliffs.png`
- `resources/maps/world/chapter1/previews/current_slope_cliff_tiles.png`

---

## 한 줄 요약

Forge는 Python 3.10 + `--api`로 띄우고, GPT는 `tools/forge/jobs/*.json`만 작성하며, `tools/forge/run_job.py`가 img2img/ControlNet 호출과 48px 분할까지 수행한다.
