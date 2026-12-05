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


## 디렉터리 구조와 각 파일 설명
```powershell
assembler/
├── README.md                # 어셈블러 실행법, 빌드 방법, CPUlator에서 .bin을 적재하는 절차
├── Makefile                 # src/의 C 파일들을 GCC로 컴파일해 어셈블러 실행 파일을 만드는 빌드 규칙
├── assembler.exe            # Windows용 어셈블러 실행 파일. .s를 입력받아 .bin을 생성
├── 동작설명.md               # 2패스 구조, 라벨 주소 계산, 명령어 인코딩, 바이너리 출력 과정을 설명
├── 구현과정.md               # 아키텍처 설계부터 과제 요구사항 보완까지의 구현 과정과 AI 사용 기록
├── 검증과정.md               # 제공 예제의 CPUlator 실행, 생성된 기계어 점검, 직접 작성한 코드의 검증 방법
│
├── src/                     # 어셈블러 구현 소스
│   ├── main.c               # 프로그램 진입점. 실행 옵션과 파일 경로를 읽고 파싱·조립·출력을 순서대로 호출
│   ├── assembler.h          # 여러 C 파일이 공유하는 자료형, 함수 선언, 시작 주소 0x00010000을 정의
│   ├── parser.c             # .s 파일을 줄 단위로 읽어 라벨, 명령어 또는 지시어, 피연산자로 분리
│   ├── assembler.c          # Pass 1에서 섹션·라벨 주소를 계산하고 Pass 2에서 명령어와 데이터를 생성
│   ├── symbol_table.c       # 라벨과 .equ 상수를 등록·조회하고, 중복 정의와 내장 심볼을 처리
│   ├── instruction_table.c  # add, lw, beq 등 각 명령어의 피연산자 형식과 opcode·funct 값을 정의
│   ├── register_table.c     # x2와 sp처럼 같은 범용 레지스터를 가리키는 이름을 번호로 변환
│   ├── csr_table.c          # mstatus, mtvec 등 제어·상태 레지스터(CSR)의 이름을 CSR 번호로 변환
│   ├── expression.c         # 숫자, 심볼, 연산자가 들어간 수식을 계산해 즉시값이나 주소를 구함
│   ├── encoder.c            # li·la 등 가상 명령을 실제 명령으로 펼치고 R/I/S/B/U/J 형식의 32비트 기계어를 생성
│   ├── directive.c          # .word, .ascii, .space, .align 등 지시어의 크기와 출력할 데이터를 계산
│   ├── binary_writer.c      # 기계어와 데이터를 리틀 엔디언 .bin으로 저장하고, --list 지정 시 .lst도 작성
│   └── utils.c              # 문자열 정리, 메모리 할당, 피연산자 수·값 범위 검사, 오류 메시지 출력
│
├── examples/                # CPUlator에서 어셈블러 동작을 확인하는 예제 4쌍
│   ├── asm_example1.s       # 스톱워치 소스. 버튼으로 시작·정지·초기화하고 시간을 7세그먼트에 표시
│   ├── asm_example1.bin     # 스톱워치를 조립한 바이너리 (716바이트)
│   ├── asm_example2.s       # 반응 속도 측정 소스. LED가 켜진 뒤 버튼을 놓기까지 걸린 시간을 측정
│   ├── asm_example2.bin     # 반응 속도 측정 프로그램을 조립한 바이너리 (796바이트)
│   ├── asm_example3.s       # VGA 공 튀기기 소스. 공을 그리고 속도·색상·충돌 횟수를 제어
│   ├── asm_example3.bin     # VGA 공 튀기기를 조립한 바이너리 (884바이트)
│   ├── asm_example4.s       # UART 명령 셸 소스. HELP, LED, HEX, SW, TIMER 명령을 처리
│   └── asm_example4.bin     # UART 명령 셸을 조립한 바이너리 (2,380바이트)
│
```
└── images/                  # 동작설명.md에서 사용하는 그림
    ├── image1.svg           # 전체 구조도. main(), 두 패스, 심볼·명령어 테이블, 인코더의 관계
    ├── image2.png           # Pass 2 상세도. 라벨 주소와 인코딩 정보를 조회해 prog.bin을 만드는 과정
    └── image3.png           # Pass 1 상세도. 소스를 읽어 메모리를 배치하고 라벨 주소를 기록하는 과정
