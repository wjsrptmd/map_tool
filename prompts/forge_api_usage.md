# Forge API 사용 방법

`map_tool`의 이미지 리소스를 Stable Diffusion WebUI Forge API로 만들기 위한 사용 안내다.
Forge와 통신하는 스크립트는 `tools/forge/run_job.py` 하나이며, 작업 내용은 JSON 파일로 넘긴다.
전체 제작 절차와 규칙은 `prompts/forge_asset_workflow.md`, 파이프라인 설계는 `prompts/forge_api_asset_pipeline_prompt.md`를 따른다.

## 1. 구성 요소

| 항목 | 값 |
|---|---|
| Forge 경로 | `C:\projects\webui_forge_cu121_torch231\webui` |
| 실행 파일 | `webui-user.bat` |
| API 주소 | `http://127.0.0.1:7860` |
| 필수 실행 옵션 | `COMMANDLINE_ARGS`에 `--api` |
| 통신 스크립트 | `tools/forge/run_job.py` |
| 작업 파일 폴더 | `tools/forge/jobs/*.json` |
| 기본 출력 폴더 | `tools/forge/out/` |

## 2. Forge 켜기

1. `webui-user.bat`을 편집해 `set COMMANDLINE_ARGS=--api`가 들어 있는지 확인한다.
2. `webui-user.bat`을 실행한다.
3. 콘솔에 주소가 뜨고 `http://127.0.0.1:7860`이 열리면 준비가 끝난다.

## 3. 연결 확인

```bash
curl -s -o /dev/null -w "HTTP %{http_code}\n" http://127.0.0.1:7860/sdapi/v1/sd-models
```

- `HTTP 200`이면 API가 켜져 있는 것이다.
- 연결이 안 되면 Forge가 꺼져 있거나 `--api` 옵션이 빠진 것이다.
- `run_job.py`도 실행 때 같은 주소(`/sdapi/v1/sd-models`)를 먼저 호출해 API가 닫혀 있으면 바로 중단한다.

## 4. 실행 방법

```bash
# 요청 내용만 확인한다. Forge를 호출하지 않는다.
python tools/forge/run_job.py tools/forge/jobs/<작업이름>.json --dry-run

# 실제 생성
python tools/forge/run_job.py tools/forge/jobs/<작업이름>.json
```

- 경로는 저장소 루트(`map_tool/`) 기준이다. 절대 경로도 쓸 수 있다.
- `--dry-run`은 호출 주소, 입력·출력 경로, 프롬프트, 주요 값을 출력한다. 입력 이미지와 ControlNet 이미지 파일은 읽으므로 파일이 없으면 이 단계에서 오류가 난다.
- 실제 실행은 `POST /sdapi/v1/img2img`를 호출하고, 결과 이미지 중 **첫 번째 한 장**만 저장한다.
- 타일 분할(`slice`)을 쓰면 Pillow가 필요하다: `pip install pillow`

## 5. 작업 파일(JSON) 형식

### 5.1 최소 예시

```json
{
  "init_image": "resources/maps/images/cozy_forest/grass_0.png",
  "output_image": "tools/forge/out/result.png",
  "prompt": "top-down pixel art grass tile, muted sage green, hard pixel edges",
  "negative_prompt": "black image, blur, text, watermark"
}
```

### 5.2 필드와 기본값

필수 항목은 `init_image`, `prompt` 두 개뿐이다.

| 필드 | 기본값 | 설명 |
|---|---|---|
| `init_image` | (필수) | img2img 입력 이미지 |
| `prompt` | (필수) | 프롬프트 |
| `negative_prompt` | `""` | 네거티브 프롬프트 |
| `output_image` | `tools/forge/out/result.png` | 결과 저장 경로 |
| `base_url` | `http://127.0.0.1:7860` | Forge API 주소 |
| `timeout_sec` | `300` | 생성 요청 대기 시간(초) |
| `steps` | `24` | 샘플링 단계 |
| `cfg_scale` | `6` | 프롬프트 반영 강도 |
| `denoising_strength` | `0.4` | 원본 변형 정도. 낮을수록 원본에 가깝다 |
| `width` | `384` | 출력 너비 |
| `height` | `48` | 출력 높이 |
| `sampler_name` | `Euler a` | 샘플러 |
| `resize_mode` | `0` | 크기 맞춤 방식 |
| `batch_size` | `1` | 한 번에 만드는 장수 |
| `n_iter` | `1` | 반복 횟수 |
| `seed` | `-1` | `-1`이면 무작위 |

### 5.3 ControlNet (`controlnet` 배열)

배열의 각 항목이 ControlNet 한 개다. `image`만 필수다.

| 필드 | 기본값 |
|---|---|
| `image` | (필수) |
| `enabled` | `true` |
| `module` | `ip-adapter_clip_sd15` |
| `model` | `ip-adapter_sd15 [6a87a3a3]` |
| `weight` | `0.6` |
| `resize_mode` | `Crop and Resize` |
| `low_vram` | `false` |
| `processor_res` | `512` |
| `threshold_a`, `threshold_b` | `64`, `64` |
| `guidance_start`, `guidance_end` | `0.0`, `1.0` |
| `control_mode` | `Balanced` |
| `pixel_perfect` | `true` |

- Forge에 ControlNet 확장과 `model`에 적은 모델이 설치되어 있어야 한다.
- 설치된 모델 이름은 Forge 웹 UI의 ControlNet 항목이나 `GET /controlnet/model_list`로 확인한다.

```json
"controlnet": [
  {
    "image": "resources/maps/images/cozy_forest/grass_0.png",
    "weight": 0.6
  }
]
```

### 5.4 타일 분할 (`slice`)

결과 이미지를 가로로 잘라 타일 파일로 저장한다.

| 필드 | 기본값 | 설명 |
|---|---|---|
| `tile` | `48` | 타일 한 변의 픽셀 수 |
| `out_dir` | (필수) | 타일 저장 폴더 |
| `name_pattern` | `tile_{index:02d}.png` | 파일 이름 형식 |

- 결과 이미지의 **너비는 `tile`의 배수, 높이는 `tile`과 같아야 한다.** 아니면 오류가 난다.
- 예: `width` 384, `height` 48이면 48px 타일 8개가 나온다.

```json
"slice": {
  "tile": 48,
  "out_dir": "tools/forge/out/tiles",
  "name_pattern": "tile_{index:02d}.png"
}
```

## 6. 현재 있는 작업 파일

`tools/forge/jobs/` 안에 있는 파일이다.

- `diagnostic_img2img.json`: 연결과 생성이 되는지 확인하는 진단용
- `vertical_cliff_east_001.json`, `vertical_cliff_west_001.json`
- `tapered_vertical_cliff_east_002.json`, `tapered_vertical_cliff_west_002.json`

처음 연결을 확인할 때는 `diagnostic_img2img.json`을 `--dry-run`으로 먼저 보고, 문제가 없으면 실제로 실행한다.

## 7. 오류 대응

| 메시지 | 원인과 해결 |
|---|---|
| `Cannot reach Forge API ... Is Forge running with --api?` | Forge가 꺼져 있거나 `--api`가 빠졌다. `webui-user.bat`을 다시 실행하고 3번으로 확인한다. |
| `HTTP 4xx/5xx from ...` | Forge가 요청을 거절했다. 메시지의 본문을 읽는다. ControlNet 모델 이름 불일치가 흔한 원인이다. |
| `Forge returned no images` | 생성 결과가 없다. Forge 콘솔의 오류를 확인한다. |
| `Tile slicing needs Pillow` | `pip install pillow`를 실행한다. |
| `Expected width multiple of 48 and height 48` | `width`, `height`, `slice.tile` 값을 맞춘다. |
| `FileNotFoundError` | `init_image`나 ControlNet `image` 경로가 틀렸다. |
| 시간 초과 | `timeout_sec`를 늘린다. |

## 8. 작업 원칙

- Forge API가 꺼져 있으면 생성을 시도하지 말고 사용자에게 Forge 실행을 요청한다.
- 생성 전에는 항상 `--dry-run`으로 입력 경로와 값을 확인한다.
- 긴 실행 로그는 그대로 붙이지 말고 결과 경로와 핵심 오류만 보고한다.
- 작업 JSON은 `tools/forge/jobs/`에 두고, 결과는 `tools/forge/out/`에 저장한다.

## 9. 확인 기록

2026-12-07에 이 PC에서 확인한 상태다. 환경이 바뀌면 달라질 수 있다.

- `http://127.0.0.1:7860/sdapi/v1/sd-models`가 HTTP 200으로 응답했다.
- `webui-user.bat`의 `COMMANDLINE_ARGS`는 `--api`였다.
- 로드된 모델은 `animagine-xl-4.0-opt.safetensors` 한 개였다.
- ControlNet 모듈 목록 API는 응답했지만, 모델 목록에서 `ip-adapter` 모델은 찾지 못했다. ControlNet을 쓰는 작업을 돌리기 전에 모델 설치 여부를 확인한다.
- 시스템 Python은 3.9.0이고 Pillow는 설치되어 있지 않았다.
- `diagnostic_img2img.json`의 `--dry-run`은 정상 통과했다.
