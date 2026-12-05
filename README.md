## 사용법

Windows x64에서는 이 폴더에 포함된 `assembler.exe`를 바로 실행할 수 있다. 이 폴더에서 PowerShell을 열고 다음 명령을 실행한다.

```powershell
.\assembler.exe .\examples\asm_example1.s .\stopwatch.bin
.\assembler.exe --list .\examples\switch_led.s
```

출력 경로를 생략하면 입력과 같은 폴더에 같은 이름의 `.bin`을 생성한다. 두 번째 명령은 `examples/switch_led.bin`과 `examples/switch_led.lst`를 만든다. `-o 출력.bin`으로 경로를 지정할 수도 있다. 잘못된 명령어, 정의되지 않은 라벨, 범위를 벗어난 즉시값 등은 소스 파일 이름과 줄 번호로 알려 준다.

소스를 다시 빌드할 때는 이 폴더에서 Windows MinGW-w64 환경의 `mingw32-make` 또는 Linux 환경의 `make`를 실행한다. Linux에서 생성되는 실행 파일 이름은 `assembler`다.

## CPUlator에서 실행

1. RISC-V DE10-Lite 시뮬레이터를 연다.
2. **Memory** 탭에서 오른쪽 위 **»**를 눌러 **Load/Save Memory**를 연다.
3. **Format**을 **Raw**로 바꾼다. **Load** 아래의 **Start address**에 `00010000`을 입력하고 **Load from file …**에서 원하는 `.bin`을 선택한다.
4. **Disassembly** 탭의 **Go to address, label, or register**에 `00010000`을 입력하고 Enter를 누른다. 나타난 **주소 00010000 행을 더블클릭**해 **Registers → pc**가 `00010000`인지 확인한 뒤 **Continue (F3)**를 누른다. 다른 예제로 전환할 때는 새 시뮬레이터에서 같은 절차를 따르면 주변장치 상태도 초기화된다.

메모리 파일의 형식과 프로그램 카운터 설정은 CPUlator 공식 설명서에서 확인할 수 있다.

Raw 파일에는 ELF 코드 섹션 정보가 없다. 시작 주소와 `pc`가 모두 올바른데 첫 명령에서 **Outside a code section**으로 멈추면, **Settings → Debugging Checks**에서 **Instruction fetch: Outside a code section** 항목만 해제하고 실행한다. CPUlator의 해당 메시지 설명
