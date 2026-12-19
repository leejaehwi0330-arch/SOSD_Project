#pragma once
#include "QueryGenerator.h"
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

struct BenchmarkResult {
    double buildMs = 0.0;
    
    double successNsPerQuery = 0.0;
    double failureNsPerQuery = 0.0;

    size_t indexBytes = 0;

    bool successCorrect = false;
    bool failureCorrect = false;
};

class FAST;

class Benchmark {
public:
    static BenchmarkResult Run(
        FAST& index,
        const uint32_t* data,
        size_t dataSize,
        const QuerySet& queries,
        uint32_t processId,
        const std::filesystem::path& queryResultsPath
    );

    static bool AppendCsv(
        const std::filesystem::path& path,
        const std::string& dataset,
        uint32_t processId,
        const BenchmarkResult& result
    );
};
