
sjson 只接受 UTF-8 / 纯 ASCII 编码的文件，实际上 json 标准还可选支持 UTF-16 或 UTF-32 编码（网络交换时必须使用 UTF-8）。

sjson 对于 number，只能接受 int64_t 类型整数和 double 类型浮点数，超出范围会抛出异常。使用 get<int> 效果同 get<int64_t>，返回的都是 64 位。
