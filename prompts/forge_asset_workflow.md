# Forge·내장 이미지 편집 혼합 리소스 제작 작업 규칙

이 문서는 `map_tool`의 이미지 리소스를 Forge로 저비용 초안 제작하고, 품질이 중요한 승인 후보만 내장 이미지 편집으로 최종화해 프로젝트에 적용하는 표준 절차를 정의한다.

## 역할 분담

- 사용자: `webui-user.bat`을 실행해 Forge API 서버를 켠다.
- GPT: 기존 리소스를 분석하고 Forge job JSON 작성, 후보 평가, 최종 이미지 편집과 프로젝트 적용을 담당한다.
- Forge: 로컬 GPU로 여러 콘셉트·시드 후보를 저비용으로 생성한다.
- 내장 이미지 편집: 사용자가 고른 후보 한 장의 품질 보정, 방향 변형과 일관성 유지를 담당한다.
- `tools/forge/run_job.py`: Forge API 호출, 결과 저장 및 타일 분할을 담당한다.

사용자가 별도로 허용하지 않는 한 C++ 소스코드는 수정하지 않는다.

## Forge 실행 조건

- Forge 경로: `C:\projects\webui_forge_cu121_torch231\webui`
- 실행 파일: `webui-user.bat`
- API 주소: `http://127.0.0.1:7860`
- Forge 실행 옵션에 `--api`가 포함되어 있어야 한다.
- API가 실행 중이 아니면 이미지 생성을 시도하지 않고 사용자에게 Forge 실행을 요청한다.

## 기본 혼합 작업 절차

1. Forge API가 실행 중인지 확인한다.
2. 기존 `resources` 이미지, JSON 구조, 타일 크기와 배치를 확인한다.
3. 재사용할 job 템플릿과 기존 스타일 참고 이미지를 선택한다.
4. `tools/forge/jobs/`에 작업별 job JSON을 작성하거나 수정한다.
5. 다음 명령으로 경로와 설정을 먼저 검사한다.

   ```text
   python tools/forge/run_job.py <job.json> --dry-run
   ```

6. 이상이 없으면 실제 생성을 실행한다.

   ```text
   python tools/forge/run_job.py <job.json>
   ```

7. Forge에서는 콘셉트와 실루엣을 판단할 수 있는 후보만 만들고, 방향별 이미지나 전체 애니메이션을 반복 생성하지 않는다.
8. 결과와 분할 타일은 사용자 승인 전까지 `tools/forge/out/`에만 저장한다.
9. 후보가 여러 개면 축소된 비교 프리뷰 한 장을 만들어 사용자에게 보여준다.
10. 사용자가 정면 또는 기본 후보 한 장을 선택하면 그 후보만 내장 이미지 편집으로 최종 보정한다.
11. 내장 이미지 편집은 검은 얼룩·배경·윤곽 보정과 필요한 후면·오른쪽 측면 제작에만 사용한다.
12. 왼쪽 측면은 오른쪽 이미지를 좌우 반전하고, 64×64 정규화·팔레트 정리·타일 분할은 로컬 스크립트로 처리한다.
13. 사용자가 최종 결과에 `OK` 또는 적용 승인을 해야 프로젝트 반영 단계로 이동한다.

## 비용 절감 원칙

- Forge를 대량 후보 생성과 시드·색상·의상 탐색에 우선 사용한다.
- 내장 이미지 편집 호출은 캐릭터 기준으로 정면 보정 1회, 후면 1회, 오른쪽 측면 1회를 기본 상한으로 삼는다.
- 왼쪽 방향은 오른쪽 반전으로 만들고 동일 이미지를 다시 생성하지 않는다.
- 걷기 프레임은 가능한 한 로컬 픽셀 편집과 규칙 기반 변형으로 제작한다.
- Forge 실패 후보를 내장 도구로 반복 구조하지 않고, Forge에서 먼저 새로운 시드를 탐색한다.
- 타일처럼 반복 구조와 정확한 격자가 중요한 리소스는 기존처럼 Forge와 로컬 후처리를 우선한다.

## 사용자 승인 전 규칙

- `resources/`의 실제 리소스를 덮어쓰지 않는다.
- 맵 파일, 오브젝트 배치와 실제 사용 JSON을 변경하지 않는다.
- 생성 결과는 `tools/forge/out/`에서만 관리한다.
- 긴 실행 로그를 대화에 그대로 출력하지 않고 결과 경로와 핵심 오류만 보고한다.
- 사용자가 결과를 비교할 수 있도록 생성 설정과 프리뷰를 함께 제공한다.

## 사용자 승인 후 적용 절차

사용자가 결과를 확인하고 `OK`라고 하면 GPT가 다음 작업을 수행한다. 사용자가 직접 파일을 옮길 필요는 없다.

1. 교체 대상 리소스와 JSON을 날짜가 포함된 폴더에 백업한다.
2. 승인된 Forge 결과 또는 내장 이미지 편집 최종본을 적절한 `resources/` 경로로 복사한다.
3. 필요한 경우 48×48 단위로 타일을 분할한다.
4. `map_info.json`, `object_info.json`, 배치 JSON 등에 이미지 경로와 타일 ID를 연결한다.
5. 요청된 맵에 타일과 오브젝트를 적용한다.
6. 이미지 크기, 투명도, JSON 문법, 참조 경로, 타일 연결과 충돌을 검사한다.
7. 전체 맵 프리뷰를 생성하고 최종 적용 결과를 보고한다.
8. 최종 승인과 검증이 완료되면 프리뷰·비교 이미지, 백업용 이미지와 미사용 생성 후보를 삭제한다.
9. 프로젝트에는 실제로 사용할 최종 이미지만 남기고, JSON과 맵에는 해당 최종 이미지 경로만 연결한다.

이미지 정리 규칙은 생성 이미지에 적용한다. 원본 리소스와 JSON·맵 파일의 백업은 별도 지시가 없는 한 보존한다.

## 기본 생성 규격

- 기본 타일: 48×48
- 절벽 8타일 스트립: 384×48
- 세로 경사: 96×144, 2×3 타일
- 좌우 경사: 144×96, 3×2 타일
- Steps: 24
- CFG Scale: 6
- Denoising Strength: 0.35~0.45
- Sampler: `Euler a`
- 기존 형태를 유지해야 할 때는 img2img를 우선한다.

## 스타일 원칙

- `resources/maps/images/cozy_forest/`의 팔레트와 픽셀 밀도를 기준으로 한다.
- 기존 리소스 경로를 job의 `init_image` 또는 `controlnet` 참고 이미지로 명시한다.
- 48×48 격자와 타일 경계를 정확히 유지한다.
- 흐림, 안티앨리어싱, 부드러운 그라데이션과 사실적인 질감을 피한다.
- 기존 타일보다 지나치게 밝거나 상세한 결과를 피한다.
- 연결 타일 사이에 경계선, 색상 단절과 잘못된 이음새가 없어야 한다.

## 토큰 절약 원칙

- 검증된 job 템플릿과 공통 프롬프트를 재사용한다.
- 작업마다 달라지는 값과 출력 경로만 수정한다.
- 반복 생성과 변형은 Forge에서 일괄 처리한다.
- 대화에는 긴 로그나 모든 원본을 올리지 않고 비교 프리뷰와 요약만 제공한다.
- 승인된 결과만 프로젝트에 적용해 재작업을 줄인다.

## 현재 작업

이 섹션은 새로운 리소스 작업을 시작하거나 요구사항이 변경될 때마다 계속 업데이트한다.

- 작업 대상: 마을 여성 주민 01 배치·무작위 순회·일상 대화
- 상태: **`0_1.map` 배치 및 대화 연결 완료 (2026-12-07)**
- 수정 내용:
  - 후속 첨부 게임 화면을 기준으로 주민 표시 높이를 주인공과 같은 60px로 확대하고 발 기준선을 62행으로 통일했다.
  - `down`, `up`, `right` 방향에 실제 팔·다리 동작이 다른 4프레임 보행 시트를 만들고 `left`는 `right`를 반전해 적용했다.
  - 방향별 idle은 각 보행 시트의 중립 프레임과 동일한 축척으로 교체했다.
  - 네 방향 walk는 모두 256×64, idle은 64×64이며 방향별 4프레임이 서로 다르고 순수 검은 픽셀은 0개다.
  - 캐릭터 `00000003`을 `0_1.map`의 `(15,8)` 길 타일에 `ch1_villager_woman_01_0001`로 배치했다.
  - 기존 `move { speed: 1, radius: 5 }` 설정을 사용해 시작점 주변을 무작위로 순회한다.
  - 반경 5 안의 61개 맨해튼 셀이 통행 가능하게 연결되어 있고 시작 셀에 타일·오브젝트 충돌이 없음을 확인했다.
  - `dialogueSetId`와 `interactionId`를 `ch1_villager_woman_01`로 연결했다.
  - 일상적인 안부 대사 3개를 각각 한 번의 상호작용으로 순환하도록 변경했다.
  - 백업: `resources/maps/world/backups/before_place_villager_woman_01_20261207/`
  - 이미지와 C++ 코드는 변경하지 않았다.

- 작업 대상: 큰 나무를 절벽이 아닌 언덕 내부 평지에 배치
- 상태: **큰 나무 2개 언덕 내부 평지 재배치 및 검증 완료 (2026-12-07)**
- 수정 내용:
  - 배치 기준을 “언덕 전체 금지”가 아니라 “통행 불가 절벽 경계만 금지”로 확정했다.
  - `ch1_1_0_big_tree_0012`를 언덕 내부 `(30,3)`에 배치했다.
  - `ch1_1_0_big_tree_0021`을 언덕 내부 `(30,5)`에 배치했다.
  - 두 나무의 2×2 범위는 모두 언덕 ID `00000166~00000309`에 속하면서 `canEnter=true`인 내부 평지다.
  - 절벽 경계 겹침 0건, 오브젝트 충돌 중복 0건, 맵 밖 배치 0건을 확인했다.
  - 백업: `resources/maps/world/chapter1/backups/before_move_trees_inside_hill_20261207/object_placements.json`
  - 이미지, `object_info.json`과 C++ 코드는 변경하지 않았다.

- 작업 대상: 절벽 위 큰 나무 오브젝트 제거
- 상태: **이전 임시 배치 — 언덕 내부 평지 재배치로 대체됨 (2026-12-07)**
- 수정 내용:
  - `0_1.map`의 `ch1_1_0_big_tree_0012`를 `(30,1)`에서 일반 풀 지형 `(26,1)`로 이동했다.
  - `0_1.map`의 `ch1_1_0_big_tree_0021`을 `(28,6)`에서 일반 풀 지형 `(26,3)`로 이동했다.
  - 두 나무의 2×2 시각 범위와 아래쪽 충돌 행은 모두 통행 가능한 풀 타일 위에 있다.
  - chapter1 전체에서 큰 나무의 절벽 겹침 0건, 충돌 셀의 절벽 겹침 0건, 오브젝트 충돌 중복 0건, 맵 밖 배치 0건을 확인했다.
  - 백업: `resources/maps/world/chapter1/backups/before_move_cliff_trees_20261207/object_placements.json`
  - 이미지, `object_info.json`과 C++ 코드는 변경하지 않았다.

- 작업 대상: 큰 집 지붕 아래 길 노출 제거 및 위쪽 통행 복원
- 상태: **큰 농가 지붕 알파 보정·통행 복원·전체 배치 검증 완료 (2026-12-07)**
- 수정 내용:
  - `large_farmhouse.png`의 초록 지붕 내부 알파가 `19~167`까지 낮아 아래 길 타일이 비치는 것이 원인이었다.
  - 런타임 페이드나 투명도 변경 기능은 추가하지 않고, 지붕 내부만 불투명하게 보정한 `large_farmhouse_opaque_roof.png`를 생성했다.
  - 오브젝트 `00000009`의 이미지 경로를 보정 이미지로 변경했다.
  - 큰 집 `00000007`, `00000008`, `00000009`의 첫 충돌 행을 각각 `00`, `000`, `0000`으로 복원해 집 위쪽 통행을 다시 허용했다.
  - chapter1 10개 맵의 오브젝트 이미지 경로, 충돌 마스크 크기와 배치를 검사했으며 오류 0건, 충돌 중복 0건, 맵 밖 충돌 셀 0건이다.
  - 백업: `resources/objects/backups/before_house_roof_alpha_20261207/`, `resources/objects/backups/before_house_roof_passability_restore_20261207/`
  - C++ 코드는 변경하지 않았다.

- 작업 대상: 큰 집 뒤 캐릭터 노출 방지
- 상태: **큰 집 지붕 행 충돌 보강 및 전체 배치 검증 완료 (2026-12-07)**
- 수정 내용:
  - `resources/objects/object_info.json`의 큰 집 `00000007`, `00000008`, `00000009` 지붕 행을 통행 가능에서 통행 불가로 변경했다.
  - 충돌 마스크는 각각 `11/11`, `111/111/111`, `1111/1111/1111`이다.
  - 캐릭터가 집 지붕 아래 셀에 진입해 머리 부분만 집 위로 노출되는 상황을 리소스 설정으로 차단했다.
  - chapter1 10개 맵의 모든 오브젝트 배치를 검사했으며 충돌 셀 중복 0건, 맵 밖 충돌 셀 0건이다.
  - 백업: `resources/objects/backups/before_house_roof_collision_20261207/object_info.json`
  - 이미지와 C++ 코드는 변경하지 않았다.

- 작업 대상: 최종 단일 진입 경사·절벽 언덕만 유지
- 상태: **단일 정상·2칸 절벽 높이·긴 경사로의 상하·좌우 008 후보 생성, 사용자 승인 대기 (2026-12-04)**
- 높이 2 단일 언덕 008 후보:
  - `tools/imagegen/out/cliff_ramp_height2_single_vertical_south_008.png` — 남쪽 단일 진입 상하형
  - `tools/imagegen/out/cliff_ramp_height2_single_horizontal_left_008.png` — 왼쪽 단일 진입 좌우형
  - 정상과 외곽 경계는 각각 하나이며 절벽 면 자체가 2타일 높이로 길다.
  - 하나의 평평한 풀 경사로가 지면에서 정상까지 이어지고 높이 1 경사보다 약 2배 길다.
  - 중간 단, 내부 언덕, 두 번째 경계와 테라스는 사용하지 않았다.
  - 두 후보 모두 1254×1254이며 승인 전이므로 맵, JSON과 현재 006 리소스는 변경하지 않았다.
- 높이 2 언덕 007 후보:
  - `tools/imagegen/out/cliff_ramp_height2_vertical_south_007.png` — 남쪽 단일 진입 상하형
  - `tools/imagegen/out/cliff_ramp_height2_horizontal_left_007.png` — 왼쪽 단일 진입 좌우형
  - 바깥쪽 낮은 언덕과 안쪽 높은 언덕으로 정확히 두 개의 1칸 절벽 단을 구성했다.
  - 하나의 평평한 풀 경사로가 두 경계를 연속으로 통과하며 높이 1 경사보다 약 2배 길게 보이도록 두 상승 지점을 떨어뜨렸다.
  - 각 상승 지점의 절벽 끝은 진입 방향 바깥쪽으로 낮아지며 경사로에서 사라진다.
  - 현재 승인된 006의 풀 타일, 어두운 경계색, 흙·돌 절벽 스타일을 참고했다.
  - 두 후보 모두 1254×1254이며 승인 전이므로 맵, JSON과 현재 006 리소스는 변경하지 않았다.
  - 사용자 요구를 2단 언덕으로 잘못 해석한 폐기 후보이며 파일은 삭제했다.
- 경계 추가 톤 조정 006 적용:
  - 리소스: `resources/maps/images/cozy_forest/toned_boundary_hills_006/`
  - 005의 녹색 외곽 림에 주변 `grass_0.png` 색상을 추가로 28% 혼합했다.
  - 언덕 형태, 내부·주변 기본 풀 패턴, 흙·돌 절벽, 단일 진입구와 통행 설정은 유지했다.
  - 상하형 ID `00000166~00000309`, 좌우형 ID `00000310~00000453`과 기존 맵 위치를 유지했다.
  - 총 288타일: 통행 가능 215타일, 외곽 경계·절벽 통행 불가 73타일
  - 이전 `toned_boundary_hills_005/` 리소스는 백업 후 삭제했다.
  - 백업: `resources/maps/world/chapter1/backups/before_toned_boundary_hills_006_20261204/`
  - 미리보기: `0_1_toned_boundary_vertical_006*.png`, `1_0_toned_boundary_horizontal_006*.png`
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로와 중복 ID를 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 경계 톤 조정 005 적용:
  - 리소스: `resources/maps/images/cozy_forest/toned_boundary_hills_005/`
  - 004의 언덕 형태, 내부·주변 기본 풀 패턴, 흙·돌 절벽과 단일 진입구는 유지했다.
  - 녹색 외곽 림만 주변 `grass_0.png` 색상과 42% 혼합해 과도한 밝기와 채도를 낮췄다.
  - 상하형 ID `00000166~00000309`, 좌우형 ID `00000310~00000453`과 기존 맵 위치를 유지했다.
  - 총 288타일: 통행 가능 215타일, 외곽 경계·절벽 통행 불가 73타일
  - 이전 `grass_match_hills_004/` 리소스는 백업 후 삭제했다.
  - 백업: `resources/maps/world/chapter1/backups/before_toned_boundary_hills_005_20261204/`
  - 미리보기: `0_1_toned_boundary_vertical_005*.png`, `1_0_toned_boundary_horizontal_005*.png`
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로와 중복 ID를 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 풀 색상 통일 004 적용:
  - 리소스: `resources/maps/images/cozy_forest/grass_match_hills_004/`
  - 003의 언덕 형태, 외곽 림, 흙·돌 절벽과 단일 진입구는 그대로 유지했다.
  - 언덕 내부와 주변 배경의 생성 풀·풀 장식을 모두 프로젝트 `grass_0.png` 반복 패턴으로 교체했다.
  - 연결된 외곽 경계 성분만 보존해 사각 패치와 내부 색상 차이를 제거했다.
  - 상하형 ID `00000166~00000309`: `0_1.map`의 `x28~39`, `y0~11`
  - 좌우형 ID `00000310~00000453`: `1_0.map`의 `x28~39`, `y0~11`
  - 총 288타일: 통행 가능 215타일, 외곽 경계·절벽 통행 불가 73타일
  - 이전 `boundary_hills_003/` 리소스는 백업 후 삭제했다.
  - 백업: `resources/maps/world/chapter1/backups/before_grass_match_hills_004_20261204/`
  - 미리보기: `0_1_grass_match_vertical_004*.png`, `1_0_grass_match_horizontal_004*.png`
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로와 중복 ID를 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 외곽 경계 보강 003 후보:
  - `tools/imagegen/out/cliff_ramp_boundary_vertical_south_003.png` — 남쪽 단일 진입 상하형
  - `tools/imagegen/out/cliff_ramp_boundary_horizontal_left_003.png` — 왼쪽 단일 진입 좌우형
  - 진입구를 제외한 언덕 외곽 전체에 밝은 풀 림과 얇은 녹색 음영 경계를 연속 배치했다.
  - 뒤쪽과 옆쪽도 평지에 묻히지 않고 언덕 실루엣을 확인할 수 있으며, 앞쪽은 기존의 낮은 흙·돌 절벽을 유지했다.
  - 두 후보 모두 1254×1254이며 사용자 승인 후 프로젝트에 적용했다.
- 외곽 경계 보강 003 적용:
  - 리소스: `resources/maps/images/cozy_forest/boundary_hills_003/`
  - 상하형 ID `00000166~00000309`: `0_1.map`의 `x28~39`, `y0~11`, 남쪽 단일 진입구
  - 좌우형 ID `00000310~00000453`: `1_0.map`의 `x28~39`, `y0~11`, 왼쪽 단일 진입구
  - 총 288타일: 통행 가능 215타일, 외곽 경계·절벽 통행 불가 73타일
  - 생성 원본의 녹색 언덕 림은 보존하고 평평한 풀 영역만 프로젝트 기본 풀 타일로 치환했다.
  - 통행 판정은 풀 장식을 제외하고 방향별 외곽 경계 타일에만 적용했다.
  - 이전 `style_match_hills_002/` 리소스와 002 후보는 백업 후 삭제했다.
  - 백업: `resources/maps/world/chapter1/backups/before_boundary_hills_003_20261204/`
  - 미리보기: `0_1_boundary_vertical_003*.png`, `1_0_boundary_horizontal_003*.png`
  - 기존 ID와 맵 배치를 재사용해 오브젝트 배치와 이동된 집을 보존했다.
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로, 중복 ID와 통행 설정을 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 스타일 통일 002 후보:
  - `tools/imagegen/out/cliff_ramp_style_match_vertical_south_002.png` — 사용자가 지정한 상하형 이미지를 그대로 보존한 후보
  - `tools/imagegen/out/cliff_ramp_style_match_horizontal_left_002.png` — 동일한 낮은 절벽 두께, 흙·돌 비율, 풀 테두리와 그림자로 생성한 좌우형 후보
  - 상하형은 남쪽, 좌우형은 왼쪽에 단일 진입구가 있으며 절벽 끝은 진입 방향 바깥쪽으로 낮아져 사라진다.
  - 두 후보 모두 1254×1254이며 사용자 승인 후 프로젝트에 적용했다.
- 스타일 통일 002 적용:
  - 리소스: `resources/maps/images/cozy_forest/style_match_hills_002/`
  - 상하형 ID `00000166~00000309`: `0_1.map`의 `x28~39`, `y0~11`, 남쪽 단일 진입구
  - 좌우형 ID `00000310~00000453`: `1_0.map`의 `x28~39`, `y0~11`, 왼쪽 단일 진입구
  - 총 288타일: 통행 가능 257타일, 절벽 통행 불가 31타일
  - 이전 `one_tier_hills_001/` 리소스와 001 원본 후보는 백업 후 삭제했다.
  - 백업: `resources/maps/world/chapter1/backups/before_style_match_hills_002_20261204/`
  - 미리보기: `0_1_style_match_vertical_002*.png`, `1_0_style_match_horizontal_002*.png`
  - 기존 ID와 맵 배치를 재사용해 오브젝트 배치와 이동된 집을 그대로 보존했다.
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로, 중복 ID와 통행 설정을 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 신규 1단 언덕 적용:
  - 승인 원본: `tools/imagegen/out/cliff_ramp_one_tier_vertical_south_001.png`, `tools/imagegen/out/cliff_ramp_one_tier_horizontal_left_001.png`
  - 리소스: `resources/maps/images/cozy_forest/one_tier_hills_001/`
  - 상하형 ID `00000166~00000309`: `0_1.map`의 기존 `x28~39`, `y0~11` 배치에 남쪽 단일 진입형으로 교체했다.
  - 좌우형 ID `00000310~00000453`: `1_0.map`의 기존 `x28~39`, `y0~11` 배치에 왼쪽 단일 진입형으로 교체했다.
  - 기존 ID와 맵 배치를 재사용해 `1_0.map`의 평지로 이동한 집을 포함한 오브젝트 상태를 보존했다.
  - 총 288타일: 통행 가능 261타일, 절벽 통행 불가 27타일이다.
  - 이전 `generated_hills_001/` 리소스와 관련 후보 5장은 백업 후 삭제했고 `map_info.json`의 이전 경로 참조는 0건이다.
  - 백업: `resources/maps/world/chapter1/backups/before_one_tier_hills_001_20261204/`
  - 미리보기: `0_1_one_tier_vertical_001*.png`, `1_0_one_tier_horizontal_001*.png`
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로, 중복 ID와 통행 설정을 검증했다.
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 첨부 이미지 스타일의 2단 언덕:
  - `tools/imagegen/out/cliff_ramp_height1_reference_001.png`
  - 파일명에는 `height1`이 포함되어 있지만 이미지 구성은 바깥 언덕과 중앙 언덕이 중첩된 2단 언덕이다.
  - 신규 1단 언덕 승인 후 기존 언덕으로 분류되어 프로젝트 후보 폴더에서는 삭제했으며 백업에만 보존한다.
- 1단 언덕 후보:
  - `tools/imagegen/out/cliff_ramp_one_tier_vertical_south_001.png` — 상하형, 남쪽 단일 진입구
  - `tools/imagegen/out/cliff_ramp_one_tier_horizontal_left_001.png` — 좌우형, 왼쪽 단일 진입구
  - 두 후보 모두 한 겹의 언덕 경계만 사용하며 진입구 쪽 절벽 끝이 짧고 얇아지다가 평평한 풀 통로에서 사라진다.
  - 절벽은 밝은 풀 테두리, 짧은 흙·돌 측면, 바로 바깥쪽의 작은 그림자로 1칸 높이를 표현했다.
  - 두 승인 원본은 1254×1254이며 576×576으로 정규화한 뒤 각각 12×12, 48×48 타일로 분할해 적용했다.
- 높이 2 후보:
  - `tools/imagegen/out/vertical_ramp_hill_south_entry_height2_001.png` — 남쪽 단일 진입구, 절벽 측면 2단
  - `tools/imagegen/out/horizontal_ramp_hill_outward_left_height2_001.png` — 왼쪽 단일 진입구, 바깥 방향 절벽 끝과 절벽 측면 2단
  - 현재 승인된 높이 1 언덕의 형태와 진입 방향을 유지하면서 절벽 높이만 2단으로 확장했다.
  - 두 후보 모두 1254×1254 원본이며 아직 48×48 타일 분할, JSON 등록, 맵 배치를 하지 않았다.
  - 사용자가 승인하지 않았으며 프로젝트에 적용하지 않는다.
  - 기존 높이 1 리소스와 `0_1.map`, `1_0.map`은 변경하지 않았다.
- 정리 결과:
  - 최종 ID `00000166~00000453` 288타일만 유지했다.
  - 이전 실험 ID `00000094~00000165` 72타일을 `map_info.json`에서 제거했다.
  - `0_0.map`을 실험 경사 적용 전 기준본으로 복원했다.
  - 미사용 slope 정의 `00000003`, `00000004`를 제거하고 기존 게임용 `00000001`, `00000002`는 유지했다.
  - `cliff_gap_ramps/`, `tapered_vertical_cliffs/`와 이전 후보·비교 이미지·미리보기를 삭제했다.
  - 이전 Forge 전용 job·설치·가이드 스크립트 21개를 제거하고 공용 실행기와 현재 ImageGen 도구만 유지했다.
  - 삭제 자료는 `resources/maps/world/chapter1/backups/before_remove_old_slope_cliff_cases_20261204/`에 보존했다.
  - chapter1 10개 맵의 40×24 구조, 모든 타일 ID, 이미지 경로와 slope 배치를 검증했다.
- 방향별 적용 시트:
  - `tools/imagegen/out/vertical_ramp_hill_south_entry_003.png` — 남쪽 진입구 하나만 있는 언덕
  - `tools/imagegen/out/horizontal_ramp_hill_outward_left_003.png` — 왼쪽 진입구의 절벽 끝이 바깥을 향하는 언덕
  - 각 시트를 576×576, 12×12 타일로 정규화했다.
  - 초록 지면은 프로젝트 `grass_0.png`로 팔레트를 맞추고 생성된 절벽·돌 형태는 유지했다.
- 프로젝트 적용:
  - 리소스: `resources/maps/images/cozy_forest/generated_hills_001/`
  - 세로 언덕 ID: `00000166~00000309`, `0_1.map`의 `x28~39`, `y0~11`
  - 가로 언덕 ID: `00000310~00000453`, `1_0.map`의 `x28~39`, `y0~11`
  - 총 288타일: 통행 가능 214, 절벽 통행 불가 74
  - `0_1.map`은 남쪽 진입구만 통행 가능하며 북쪽 경계는 연속 절벽으로 닫았다.
  - `1_0.map`은 왼쪽 진입구만 통행 가능하며, 위·아래 절벽 끝이 왼쪽 바깥을 향해 낮아진다.
  - `1_0.map` 언덕 위의 `ch1_0_1_large_house_0006`을 `(35,2)`에서 평지 `(6,14)`로 이동했다.
  - 이동한 4×3 집은 다른 오브젝트와 겹치지 않고 모든 바닥 타일이 통행 가능하다.
  - 이전 실험 배치는 `before_forge003_hills_20261203` 기준 맵으로 복원 후 교체했다.
  - 백업: `resources/maps/world/chapter1/backups/before_generated_hills_001_20261203/`
  - 미리보기: `0_1_generated_vertical_hill_003*.png`, `1_0_generated_horizontal_hill_003*.png`
  - 40×24 맵 구조, ID, 이미지 경로, 통행 설정 검증 완료
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않았다.
- 이전 Forge 002 적용 상태:
- 참고 이미지 해석:
  - 언덕 외곽 전체에 1타일 높이 절벽 경계가 연속된다.
  - 경사 입구에서만 절벽 경계가 끊기고 평평한 통로로 연결된다.
  - 좌우 경사에는 가로 절벽을 반복하지 않고 서쪽/동쪽 방향 세로 절벽을 사용한다.
- Forge 후보:
  - `tools/forge/out/tapered_vertical_cliff_west_002.png` — 서쪽 외곽, 중앙 입구에서 벽이 낮아져 사라짐
  - `tools/forge/out/tapered_vertical_cliff_east_002.png` — 동쪽 외곽, 중앙 입구에서 벽이 낮아져 사라짐
  - `tools/forge/out/forge_tapered_vertical_cliff_comparison_002.png` — 002 비교 이미지
  - 이전 `vertical_cliff_*_001.png` 일정 높이 후보는 요구사항 불일치로 적용하지 않는다.
- 생성 조건:
  - 모델 `animagine-xl-4.0-opt`, img2img, 384×768 생성 후 48×384 축소
  - ControlNet 미사용, denoising `0.12`, Steps `16`, CFG `4`
  - 상·하 절벽은 이미지 끝까지 이어지고 중앙 2타일 경사 입구 직전에서만 점차 좁아지도록 구성했다.
  - 최종 이미지는 직접 제작하지 않고 Forge 출력에서 생성했다.
  - 승인 전 규칙에 따라 후보와 가이드는 `tools/forge/out`에만 저장했다.
- 적용 결과:
  - 리소스: `resources/maps/images/cozy_forest/tapered_vertical_cliffs/`
  - `map_info.json`: `00000150~00000165` 16타일 등록
  - 통행 가능 4타일(중앙 입구), 통행 불가 12타일(절벽)
  - `1_0.map`: `x18`의 세로 절벽 경계를 맵 상단부터 하단까지 연결
  - `y16`과 `y19`에서 절벽이 점차 낮아지고 `y17~18`의 3×2 좌우 경사로 이어짐
  - 좌우 경사: `x17~19`, `y17~18`, ID `00000100~00000105`
  - 미리보기: `previews/1_0_tapered_vertical_cliff_002.png`, `previews/1_0_tapered_vertical_cliff_002_region.png`
  - 백업: `resources/maps/world/chapter1/backups/before_tapered_vertical_cliffs_002_20261203/`
  - 맵 40×24, 신규 ID/이미지/통행 설정 검증 완료
  - `slope_info.json`, `slope_placements.json`, C++는 변경하지 않음
- 이전 적용 상태:
- `0_1.map` 상하 경사 언덕:
  - 우측 상단 `y8`, `x22~39`에 1타일 절벽 경계를 배치했다.
  - `x29~30`, `y7~9`에 2×3 북쪽 상승 풀 경사 `00000106~00000111`을 배치했다.
  - 미리보기: `previews/0_1_forge003_vertical_hill.png`, `previews/0_1_forge003_vertical_hill_region.png`
- `1_0.map` 좌우 경사 언덕:
  - 좌측 하단 `y17`, `x0~18`에 1타일 절벽 경계를 배치했다.
  - `x8~10`, `y16~17`에 3×2 풀 좌우 경사 `00000100~00000105`를 배치했다.
  - 미리보기: `previews/1_0_forge003_horizontal_hill.png`, `previews/1_0_forge003_horizontal_hill_region.png`
- 절벽은 `00000023~00000030`의 1타일 높이 스트립만 사용했다.
- 경사 타일은 모두 통행 가능, 절벽 타일은 모두 통행 불가다.
- 기존 길과 수변을 피한 위치에 배치했으며 `slope_info.json`, `slope_placements.json`은 변경하지 않았다.
- 백업: `resources/maps/world/chapter1/backups/before_forge003_hills_20261203/`
- 재현 도구: `tools/forge/apply_forge003_hills.ps1`
- 이전 `0_0.map` cliff-gap 연장 배치는 유지되며, 독립된 두 기둥처럼 보이는 시각 문제는 별도 보완 대상으로 남아 있다.

## 관련 문서

- `prompts/forge_api_asset_pipeline_prompt.md`
- `tools/forge/run_job.py`
- `tools/forge/jobs/`

## NPC 대화 리소스

- 작업 상태: **첫 NPC 대화 3개 및 순환 흐름 추가 (2026-12-07)**
- 대상 NPC: `ch1_west_gate_keeper_0001` (interactionId: `ch1_west_gate_keeper`)
- 리소스 폴더: `resources/dialogues/korean/ch1_west_gate_keeper/`
- 대화 파일: `00001.txt`~`00003.txt` (상호작용할 때 순환)
- 흐름 정의: `flow.json`의 `start`와 `nodes.*.next`로 순서를 지정하고 마지막에서 처음으로 돌아가도록 연결
- 맵 배치: `resources/maps/world/character_placements.json`에 `dialogueSetId`를 등록
- 선택지: 아직 추가하지 않음. 향후 노드별 `choices` 항목을 확장할 수 있도록 `flow.json`을 사용
- 작업 프롬프트: `prompts/npc_dialogue_resource_prompt.md`
- 백업: `resources/maps/world/backups/before_npc_dialogues_20261207/character_placements.json`
- 검증: 배치 JSON 및 `flow.json` 문법, 5자리 파일명, 참조 대화 파일 존재 여부, 순환 연결을 확인


- 작업 상태: **메인 스토리 4개 챕터 구조로 개편 (2026-12-07)**
- 주요 설정: 주인공은 외딴 마을에서 어머니와 단둘이 살며, 제국군이 어머니를 데려가는 장면을 목격한 뒤 어머니를 찾으러 떠남.
- 전개: 여행 도중 동료들을 만나고, 3장에서 저항군과 제국의 불멸 인체 실험을 알게 됨.
- 최종장: 주인공은 실험으로 망가져 강력한 키메라가 된 어머니와 재회하고, 제국의 불멸 계획을 저지함.
- 스토리 파일: `prompts/story.md`
- 이전 버전 백업: `prompts/backups/before_main_story_rewrite_20261207/story.md`

- 작업 상태: **마을 주민 여성 2명·남성 1명 추가 준비 (2026-12-07)**
- 대사: `resources/dialogues/korean/ch1_villager_woman_01/`, `ch1_villager_woman_02/`, `ch1_villager_man_01/`에 각 3개 대사와 순환 `flow.json` 준비
- 대사 시점: 주인공이 엄마의 납치를 목격한 직후. 납치 목격, 제국의 검진 위장, 수송차 이동 단서를 전달하며 저항군은 언급하지 않음
- 이미지: Forge API `http://127.0.0.1:7860` 미기동으로 생성 대기. 사용자 요청대로 가이드 이미지는 만들지 않음
- 캐릭터 등록·맵 배치: 이미지 후보 확인 후 진행
