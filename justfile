BUILD_DIR := justfile_directory() / "build"

HTTP_PROXY := "http://127.0.0.1:10808"

BENCH_REPO_URL := "https://github.com/ibireme/yyjson_benchmark.git"
BENCH_COMMIT := "aeefe6a44f37fccf1f9d730766abab9ffea43c6b"
BENCH_DIR := justfile_directory() / "yyjson_benchmark"
BENCH_BUILD_DIR := BUILD_DIR / "yyjson_benchmark"
BENCH_PACK_DIR := justfile_directory() / "benchmarks" / "yyjson_benchmark"
BENCH_PATCH := BENCH_PACK_DIR / "yyjson_benchmark.patch"
BENCH_WRAPPERS := BENCH_PACK_DIR / "wrappers"

# 运行示例
@run:
    just build
    {{BUILD_DIR}}/sjson_example
    {{BUILD_DIR}}/bjson_example

# 创建构建目录
@make_build:
    cmake -S {{justfile_directory()}} -B {{BUILD_DIR}} -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON

# 编译
@build:
    cmake --build {{BUILD_DIR}} -j$(nproc)

# 运行测试
@test:
    just build
    ctest --test-dir {{BUILD_DIR}} --output-on-failure

@format:
    find src include tests examples -type f \( -name '*.cpp' -o -name '*.hpp' \) -exec clang-format -i {} +

[arg("model", long="model")]
[arg("small_model", long="small_model")]
[arg("yolo", long="yolo", value="--dangerously-skip-permissions")]
@ai model="deepseek-flash[1m]" small_model="deepseek-flash" yolo="":
  HTTP_PROXY="{{HTTP_PROXY}}" HTTPS_PROXY="{{HTTP_PROXY}}" \
  ANTHROPIC_BASE_URL="https://api.deepseek.com/anthropic" \
  ANTHROPIC_AUTH_TOKEN="sk-bb703a0c339c4fbf9e8161c5f3b536e6" \
  API_TIMEOUT_MS=3000000 \
  CLAUDE_CODE_DISABLE_NONESSENTIAL_TRAFFIC=1 \
  ANTHROPIC_MODEL="{{model}}" \
  ANTHROPIC_DEFAULT_SONNET_MODEL="{{model}}" \
  ANTHROPIC_DEFAULT_OPUS_MODEL="{{model}}" \
  ANTHROPIC_DEFAULT_HAIKU_MODEL="{{small_model}}" \
  ANTHROPIC_SMALL_FAST_MODEL="{{small_model}}" \
  CLAUDE_CODE_SUBAGENT_MODEL="{{small_model}}" \
  CLAUDE_CLAUDE_CODE_EFFORT_LEVEL=max \
  CLAUDE_CONFIG_DIR="$HOME/claude-model/.sjson" \
  claude {{yolo}}

# === 常用配方 ===

# 创建一个空 commit ，带提交信息模板
@new:
  cd {{justfile_directory()}} && \
  git commit --allow-empty --edit --file={{justfile_directory()}}/.gitmessage

@forget:
  if git diff --quiet HEAD HEAD~1; then \
    git reset --soft HEAD~1 && echo "✅ 空提交已删除"; \
  fi

# 将所有文件 amend，若取消则将暂存区文件移出
@amend:
  just format
  cd "{{justfile_directory()}}" && git add . && git commit --amend

# 运行性能测试（首次自动克隆 yyjson_benchmark 并应用本地补丁）
@perf_test:
    #!/usr/bin/env bash
    set -euo pipefail

    bench_dir="{{BENCH_DIR}}"
    bench_build_dir="{{BENCH_BUILD_DIR}}"
    repo_url="{{BENCH_REPO_URL}}"
    commit="{{BENCH_COMMIT}}"

    if [ ! -d "$bench_dir/.git" ]; then
        if [ -d "$bench_dir" ]; then
            echo "错误：$bench_dir 已存在但不是 git 仓库，请手动处理" >&2
            exit 1
        fi
        echo "克隆 $repo_url ..."
        HTTP_PROXY="{{HTTP_PROXY}}" HTTPS_PROXY="{{HTTP_PROXY}}" \
            git clone --no-checkout "$repo_url" "$bench_dir"
    fi

    if ! git -C "$bench_dir" cat-file -e "${commit}^{commit}" 2>/dev/null; then
        HTTP_PROXY="{{HTTP_PROXY}}" HTTPS_PROXY="{{HTTP_PROXY}}" \
            git -C "$bench_dir" fetch --depth 1 origin "$commit"
    fi
    git -C "$bench_dir" checkout --detach "$commit" --force
    git -C "$bench_dir" checkout -- .

    if [ -z "$(ls -A "$bench_dir/vendor/yyjson" 2>/dev/null)" ]; then
        echo "初始化 submodule ..."
        HTTP_PROXY="{{HTTP_PROXY}}" HTTPS_PROXY="{{HTTP_PROXY}}" \
            git -C "$bench_dir" submodule update --init --depth 1
    fi

    git -C "$bench_dir" apply "{{BENCH_PATCH}}"
    cp "{{BENCH_WRAPPERS}}/"* "$bench_dir/src/"

    cmake -S "$bench_dir" -B "$bench_build_dir" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
        -DCMAKE_CXX_FLAGS="-Wno-template-id-cdtor"
    cmake --build "$bench_build_dir" -j"$(nproc)"

    mkdir -p "{{BUILD_DIR}}"
    "$bench_build_dir/run_benchmark" -o "{{BUILD_DIR}}/yyjson_benchmark_report.html"

# 独立测量各库解析单个 JSON 文件的峰值内存增量
@mem_test:
    #!/usr/bin/env bash
    set -euo pipefail

    data_dir="{{BENCH_DIR}}/data/json"
    if [ ! -d "$data_dir" ]; then
        echo "错误：找不到 $data_dir，请先运行 just perf_test 准备测试数据" >&2
        exit 1
    fi

    just make_build >/dev/null
    just build >/dev/null

    printf "%-8s %-24s %12s %14s\n" "lib" "file" "input(MB)" "peak_delta(MB)"
    for f in "$data_dir"/*.json; do
        size=$(stat -c %s "$f")
        for lib in sjson bjson yyjson rapidjson; do
            if out=$("{{BUILD_DIR}}/memory_bench" "$lib" "$f" 2>/dev/null); then
                IFS=$'\t' read -r l name _ delta <<<"$out"
                awk -v lib="$l" -v f="$(basename "$name")" -v s="$size" -v d="$delta" \
                    'BEGIN { printf "%-8s %-24s %12.3f %14.3f\n", lib, f, s/1048576, d/1024 }'
            else
                awk -v lib="$lib" -v f="$(basename "$f")" -v s="$size" \
                    'BEGIN { printf "%-8s %-24s %12.3f %14s\n", lib, f, s/1048576, "FAILED" }'
            fi
        done
    done
