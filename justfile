BUILD_DIR := justfile_directory() / "build"

HTTP_PROXY := "http://127.0.0.1:10808"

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
