# 제1장 · 별을 주우러 가자!

[대본과 진행표](../story/chapter1_story.md)를 따라 흰여우 마을에서 시작해 나루와 함께 왕도로 출발한다. 표식을 클릭하거나 가까이 가서 Space를 누른다. 패배하면 같은 표식으로 재도전한다. 새 저장 번호는 102다.

프로젝트 루트에서 실행한다.

```powershell
python -B chapter1/install.py
.\x64\Release\map_tool.exe --demo-self-test
```

한·영 대사, 이벤트와 테스트 경로는 scenario.py, 세 필드는 world.py, 전투 수치와 리소스 출력은 install.py에서 관리한다. 설치는 세 필드와 시작 설정, 해당 챕터 이벤트를 덮어쓴다. 캐릭터는 기존 스프라이트를 빌려 쓴다. 별의 낙하와 등잔의 빛은 대사창 지문으로 표현한다.
