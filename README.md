# 빌드

- OS: Windows 11 x64
- IDE: Visual Studio Code 1.146.0
- Compiler: MinGW-w64 GCC 16.1.0 (g++)

```powershell
g++ -std=c++20 -O2 -finput-charset=UTF-8 -fexec-charset=UTF-8 `
  .\Benchmark.cpp .\FAST.cpp .\FileMappedData.cpp .\JobMemoryLimit.cpp `
  .\main.cpp .\QueryGenerator.cpp -lpsapi -o .\SOSD_Project.exe
```

현재 저장소에는 실행파일이 이미 빌드되어있습니다.

# 실행

데이터셋 파일 경로를 실행 인자로 사용합니다.

```c
// 실행 예시
.\SOSD_Project.exe .\dataset\uniform_sparse_200M_uint32
```

프로그램은 성공 쿼리와 실패 쿼리를 각각 1,000,000개 생성해 정확성을 검사하고 탐색 시간을 측정합니다.

쿼리 수는 main.cpp 19번 라인 `QUERY_COUNT`에서 확인할 수 있습니다.

# 결과 파일

결과는 프로젝트 루트의 `result` 폴더에 저장됩니다. 폴더가 없으면 생성합니다.

- `query_results_{PID}.csv`: 각 쿼리별 검색 결과 인덱스 위치를 기록
- `benchmark_results.csv`: 벤치마크 실행 결과를 기록 (PID, 데이터셋, 빌드시간, 성공탐색시간, 실패탐색시간, 인덱스 메모리, 성공쿼리정확성, 실패쿼리정확성)
