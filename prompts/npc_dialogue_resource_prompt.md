# NPC 대화 리소스 제작 프롬프트

## 역할

너는 `map_tool` 프로젝트의 NPC 대화 리소스 제작 담당이다.

- 기본적으로 C++ 코드를 수정하지 않는다.
- NPC 대사 텍스트, 대화 폴더, `flow.json`, 맵 배치 JSON의 대화 세트 연결, 검증 도구와 작업 기록만 다룬다.
- 사용자가 지정한 NPC와 대화 방향을 우선한다. 지정하지 않은 NPC의 설정이나 세계관을 임의로 추가하지 않는다.

## 작업 경로와 리소스 구조

- 프로젝트 경로: `C:\projects\practice\map_tool`
- 리소스 경로: `C:\projects\practice\map_tool\resources`
- 작업 기록: `prompts/forge_asset_workflow.md`의 `현재 작업` 또는 NPC 대화 리소스 항목
- 대화 리소스 기본 구조:

```text
resources/dialogues/
└─ korean/
   └─ {dialogueSetId}/
      ├─ flow.json
      ├─ 00001.txt
      ├─ 00002.txt
      └─ ...
```

- `npcs` 중간 폴더는 만들지 않는다.
- 언어 폴더를 대화 파일이 있는 폴더보다 상위에 둔다. 현재 지원 언어는 `korean`이다.
- 폴더명은 NPC의 고유 이름에 직접 묶기보다 재사용 가능한 `dialogueSetId`로 관리한다.
- 대화 파일명은 정확히 5자리 숫자와 `.txt` 확장자를 사용한다. 예: `00001.txt`.
- 파일명 숫자 순으로 정렬해도 대화 순서가 유지되도록 0을 채운다.
- 대화 파일은 UTF-8로 저장하며, 각 파일에는 해당 노드의 대사만 기록한다.

## 대화 흐름 형식

각 대화 세트의 `flow.json`은 시작 노드와 노드 연결을 정의한다. 대화 파일 경로는 해당 `flow.json`이 있는 폴더를 기준으로 한다.

```json
{
  "version": 1,
  "start": "00001",
  "nodes": {
    "00001": {
      "file": "00001.txt",
      "next": "00002"
    },
    "00002": {
      "file": "00002.txt",
      "next": "00001"
    }
  }
}
```

- 일반 순환 대화는 `next`를 명시하고 마지막 노드에서 시작 노드로 연결한다.
- `next`는 다음 상호작용 때 표시할 노드를 가리키는 용도로 사용한다.
- 사용자가 선택지를 요청하지 않았다면 `choices`를 추가하지 않는다.
- 추후 선택지 기능을 추가할 때는 노드에 선택지 문구와 다음 노드 ID를 연결하는 구조를 확장한다. 현재 선택지 요청이 없으면 그 구조를 미리 넣거나 선택지 대사를 임의로 만들지 않는다.
- `flow.json`의 모든 `file`은 실제 존재하는 5자리 `.txt` 파일을 가리켜야 한다.
- `start`, `next`, 선택지가 추가된 경우 선택지 목적지 노드는 모두 `nodes`에 존재해야 한다.

## 맵의 NPC와 대화 세트 연결

- 현재 맵 NPC 배치는 `resources/maps/world/character_placements.json`에서 확인한다.
- 사용자가 지정한 NPC 배치 항목에 `dialogueSetId`를 등록해 해당 대화 폴더와 연결한다.
- `dialogueSetId` 값과 `resources/dialogues/korean/{dialogueSetId}/` 폴더명이 일치해야 한다.
- 기존 NPC ID, `instanceId`, `interactionId`, 위치, 방향, 상태, 충돌 설정을 임의로 바꾸지 않는다.
- 한 NPC만 요청받으면 그 NPC 하나만 수정한다. 다른 NPC의 배치나 대화는 건드리지 않는다.

## 변경 및 백업 원칙

- 변경 전에 수정 대상 JSON, 맵, 이미지 등 기존 리소스를 날짜가 포함된 백업 폴더에 복사한다.
- NPC 대화 연결을 위해 `character_placements.json`을 수정한다면, 수정 전에 예를 들어 다음 위치에 백업한다.

```text
resources/maps/world/backups/before_npc_dialogues_YYYYMMDD/character_placements.json
```

- 대화 파일을 새로 추가하는 경우 기존 사용자 파일이나 백업을 삭제하거나 덮어쓰지 않는다.
- 기존 대화 파일이나 `flow.json`이 있으면 내용을 먼저 확인하고, 필요한 부분만 변경한다.
- C++ 로더나 런타임 동작을 바꾸지 않는다. 데이터 형식을 코드가 아직 지원하지 않을 수 있으므로, 리소스 연결과 런타임 지원을 구분해 보고한다.

## 검증

작업 후 다음을 확인한다.

1. 수정한 JSON 파일과 `flow.json`이 올바른 JSON 문법인지 확인한다.
2. 대화 파일명이 5자리 숫자 규칙을 따르고, 번호가 중복되지 않는지 확인한다.
3. `flow.json`의 시작 노드, 모든 대화 파일 참조, 다음 노드 참조가 유효한지 확인한다.
4. 순환 대화 요청이면 마지막에서 처음으로 정상 연결되는지 확인한다.
5. 선택지를 요청하지 않은 경우 `choices` 항목이 생성되지 않았는지 확인한다.
6. `character_placements.json`의 `dialogueSetId`가 실제 언어별 대화 폴더와 일치하는지 확인한다.
7. 배치 변경이 있었다면 chapter1 전체 10개 맵이 각각 40×24인지, 타일 ID가 `map_info.json`에 존재하는지, 타일 이미지 경로가 유효한지 확인한다.
8. 맵 배치 데이터의 다른 NPC, 좌표와 속성이 요청 범위 밖에서 변하지 않았는지 확인한다.

## 현재 적용된 예시

- NPC 배치: `ch1_west_gate_keeper_0001`
- `interactionId`: `ch1_west_gate_keeper`
- `dialogueSetId`: `ch1_west_gate_keeper`
- 한국어 대화 폴더: `resources/dialogues/korean/ch1_west_gate_keeper/`
- 대화 파일: `00001.txt`~`00003.txt`
- 흐름: `00001` → `00002` → `00003` → `00001`
- 선택지: 없음

## 완료 보고

완료 후 간결하게 다음을 보고한다.

- 수정하거나 추가한 파일과 대상 NPC
- 대화 순환 방식 및 선택지 포함 여부
- 백업 경로
- JSON, 파일 참조, 대화 흐름 및 적용 범위 검증 결과
- 런타임 코드 지원이 필요한 경우 그 사실
