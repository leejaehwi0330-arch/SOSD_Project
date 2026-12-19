
#include "FileMappedData.h"
#include "JobMemoryLimit.h"
#include "QueryGenerator.h"
#include "Benchmark.h"
#include "FAST.h"

#include <Windows.h>
#include <Shellapi.h>
#include <Psapi.h>
#include <iostream>
#include <string>
#include <exception>
#include <cstdint>
#include <filesystem>
#include <vector>

#pragma comment(lib, "Psapi.lib")
#pragma comment(lib, "Shell32.lib")

using namespace std;

#define QUERY_COUNT 1000000

static std::filesystem::path GetExecutableDirectory()
{
    std::vector<wchar_t> buffer(32768);

    const DWORD length = GetModuleFileNameW(
        nullptr,
        buffer.data(),
        static_cast<DWORD>(buffer.size())
    );

    if (length == 0 || length >= buffer.size())
        return std::filesystem::current_path();

    return std::filesystem::path(
        std::wstring(buffer.data(), length)
    ).parent_path();
}

static std::filesystem::path GetProjectDirectory()
{
    const std::filesystem::path executableDirectory =
        GetExecutableDirectory();

    for (std::filesystem::path directory = executableDirectory;
        !directory.empty();) {

        std::error_code error;

        if (std::filesystem::is_directory(
            directory / L"dataset", error)) {
            return directory;
        }

        const std::filesystem::path parent =
            directory.parent_path();

        if (parent == directory) {
            break;
        }

        directory = parent;
    }

    return executableDirectory;
}

void PrintMemoryUsage(const JobMemoryLimit& memoryLimit)
{
    PROCESS_MEMORY_COUNTERS_EX pmc{};

    if (GetProcessMemoryInfo(
        GetCurrentProcess(),
        reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc),
        sizeof(pmc)))
    {
        double currentMB =
            pmc.PrivateUsage / (1024.0 * 1024.0);

        cout << "\n===== Memory Usage =====\n";
        cout << "Memory Limit: 512 MB\n";
        cout << "Current Private Usage: "
            << currentMB << " MB\n";

        size_t peakBytes = 0;

        if (memoryLimit.GetPeakProcessMemoryUsage(peakBytes)) {
            double peakMB =
                peakBytes / (1024.0 * 1024.0);

            cout << "Peak Process Memory Usage: "
                << peakMB << " MB\n";
        }
        else {
            cout << "Peak Process Memory Usage: 확인 실패\n";
        }
    }
    else {
        cout << "메모리 사용량 확인 실패\n";
    }
}

static std::string ToUtf8(const std::wstring& s)
{
    if (s.empty()) return "";

    int n = WideCharToMultiByte(
        CP_UTF8,
        0,
        s.c_str(),
        -1,
        nullptr,
        0,
        nullptr,
        nullptr
    );

    if (n <= 0) return "";

    std::string result(n, '\0');

    WideCharToMultiByte(
        CP_UTF8,
        0,
        s.c_str(),
        -1,
        result.data(),
        n,
        nullptr,
        nullptr
    );

    result.resize(n - 1);

    return result;
}

int main(int argc, char* argv[])
{
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    std::ios::sync_with_stdio(false);

    // Windows 유니코드 명령 인수 가져오기
    int wideArgc = 0;

    LPWSTR* wideArgv = CommandLineToArgvW(
        GetCommandLineW(),
        &wideArgc
    );

    if (wideArgv == nullptr) {
        std::cerr << "명령 인수를 가져오지 못했습니다.\n";
        return 1;
    }

    if (wideArgc < 2) {
        std::cout << "사용법: SOSD_Project.exe <dataset_path>\n";
        LocalFree(wideArgv);
        return 1;
    }

    // 1. 메모리 제한 설정
    JobMemoryLimit memoryLimit;

    std::wstring error;

    constexpr size_t LimitBytes =
        512ull * 1024ull * 1024ull;

    if (!memoryLimit.Apply(LimitBytes, error)) {
        std::wcerr
            << L"메모리 제한 설정 실패: "
            << error << L'\n';

        LocalFree(wideArgv);
        return 1;
    }

    std::cout << "512MB memory limit applied.\n";

    // 2. 데이터 파일 경로 확인
    const std::filesystem::path projectDirectory =
        GetProjectDirectory();

    std::filesystem::path datasetPath(wideArgv[1]);

    if (datasetPath.is_relative()) {
        datasetPath = projectDirectory / datasetPath;
    }

    std::cout << "Argument count: " << wideArgc << '\n';

    std::cout << "Dataset path: "
        << ToUtf8(datasetPath.wstring())
        << '\n';

    LocalFree(wideArgv);

    const std::filesystem::path resultDirectory =
        projectDirectory / L"result";

    std::error_code filesystemError;

    std::filesystem::create_directories(
        resultDirectory,
        filesystemError
    );

    if (filesystemError) {
        std::cerr
            << "결과 폴더를 만들 수 없습니다: "
            << ToUtf8(resultDirectory.wstring())
            << '\n';

        return 1;
    }

    // 3. File Mapping으로 데이터셋 열기
    std::cout << "Opening dataset...\n";

    FileMappedData dataset;

    if (!dataset.Open(datasetPath.wstring(), error)) {
        std::cerr
            << "데이터 열기 실패: "
            << ToUtf8(error)
            << '\n';

        return 1;
    }

    if (dataset.Size() > static_cast<uint64_t>(SIZE_MAX)) {
        std::cerr
            << "현재 플랫폼에서 처리할 수 없는 데이터 크기입니다.\n";

        return 1;
    }

    const uint32_t* data = dataset.Data();

    const size_t dataSize =
        static_cast<size_t>(dataset.Size());

    std::cout << "Dataset loaded through file mapping.\n";
    std::cout << "Key count: " << dataSize << '\n';
    std::cout << "File size: "
        << dataset.FileSize() << " bytes\n";

    // 4. 성공 및 실패 쿼리 생성
    constexpr size_t QueryCount = QUERY_COUNT;

    QuerySet queries;

    try {
        queries = QueryGenerator::Generate(
            data,
            dataSize,
            QueryCount
        );
    }
    catch (const std::exception& e) {
        std::cerr << "쿼리 생성 실패: "
            << e.what() << '\n';
        return 1;
    }

    std::cout << "Successful queries: "
        << queries.successful.size() << '\n';

    std::cout << "Unsuccessful queries: "
        << queries.unsuccessful.size() << '\n';

    FAST fast;

    const uint32_t processId =
        static_cast<uint32_t>(GetCurrentProcessId());

    const std::wstring queryResultsStem =
        L"query_results_" + std::to_wstring(processId);

    std::filesystem::path queryResultsPath;

    for (size_t suffix = 0;; ++suffix) {

        const std::wstring suffixText =
            suffix == 0
            ? L""
            : L"_" + std::to_wstring(suffix);

        queryResultsPath =
            resultDirectory /
            (queryResultsStem + suffixText + L".csv");

        const bool alreadyExists =
            std::filesystem::exists(
                queryResultsPath,
                filesystemError
            );

        if (filesystemError) {
            std::cerr
                << "쿼리 결과 파일 경로를 확인할 수 없습니다.\n";
            return 1;
        }

        if (!alreadyExists) {
            break;
        }
    }

    // 5. 벤치마크 실행
    BenchmarkResult result;

    try {
        result = Benchmark::Run(
            fast,
            data,
            dataSize,
            queries,
            processId,
            queryResultsPath
        );
    }
    catch (const std::exception& e) {
        std::cerr << "쿼리 결과 기록 실패: "
            << e.what() << '\n';
        return 1;
    }

    // 6. 벤치마크 결과 출력
    cout << "\n===== FAST 벤치마크 결과 =====\n";

    cout << "프로세스 ID: " << processId << '\n';
    cout << "빌드 시간: " << result.buildMs << " ms\n";

    cout << "성공 탐색 시간: "
        << result.successNsPerQuery << " ns/query\n";

    cout << "실패 탐색 시간: "
        << result.failureNsPerQuery << " ns/query\n";

    cout << "인덱스 메모리: "
        << result.indexBytes << " bytes\n";

    cout << "성공 쿼리 정확성: "
        << (result.successCorrect ? "통과" : "실패") << '\n';

    cout << "실패 쿼리 정확성: "
        << (result.failureCorrect ? "통과" : "실패") << '\n';

    // 7. CSV 기록
    if (!Benchmark::AppendCsv(
        resultDirectory / L"benchmark_results.csv",
        ToUtf8(datasetPath.wstring()),
        processId,
        result
    )) {
        std::cerr << "벤치마크 결과 기록 실패\n";
        return 1;
    }

    // 8. 메모리 사용량 출력
    PrintMemoryUsage(memoryLimit);

    return 0;
}
