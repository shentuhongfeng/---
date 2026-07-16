# DSP Module SCBL HP — 代码审查报告

> 审查日期: 2026-07-16 | 目标: TI TMS320C6748 | 问题总数: **51**

---

## 目录

1. [严重 (CRITICAL) — C1~C10](#严重-critical)
2. [高 (HIGH) — H1~H12](#高-high)
3. [中 (MEDIUM) — M1~M13](#中-medium)
4. [低 (LOW) — L1~L16](#低-low)
5. [问题统计与修复优先级](#统计)

---

## 严重 (CRITICAL) <a id="严重-critical"></a>

> 会导致确定性的系统故障：崩溃、数据损坏、链接错误

---

### C1. DMA 环形缓冲区回绕检测永远无法触发

**文件:** `src/ADAcquisition.c:120` | `inc/syn.h:240,339,876` (共 4 处)

```c
// 当前代码 (错误):
WrLineCount = ((((UPP->UPIS1) >> 16) & 0xffff) - 1);
if (WrLineCount == 16384)   // ← 永远不可能等于 16384!
{
    UPP->UPID0 = (uint32_t)&ddr_buffer;  // 这行代码永远不会执行
    ...
}

// WrLineCount 实际范围: 65535 (0xFFFF) ~ 16382
// 因为: UPIS1 行计数器范围 0~16383, 减 1 后最大为 16382
//      计数器为 0 时, 0-1 = 0xFFFF = 65535
```

**故障场景:** uPP DMA 写完 16384 行后继续往 `ddr_buffer[8M]` 之后的内存写入，破坏相邻数据区域。DMA 硬件自己回绕到 0 地址，但软件不知道，导致数据错位。

**修复:**
```c
// 方案1 (若 UPIS1 报告已完成行数, 1~16384):
if (WrLineCount >= 16383)  // 改为 >=

// 方案2 (若 UPIS1 报告当前行索引, 0~16383):
WrLineCount = ((UPP->UPIS1) >> 16) & 0xffff;  // 不要 -1
if (WrLineCount >= 16383)
```
**需要查阅 OMAP-L138 TRM 确认 UPIS1 行计数器的确切语义后选择方案。**

---

### C2. `savei` 变量从未声明 — 链接错误

**文件:** `inc/MDecode.h` (50+ 处引用: 行 161,162,163,164,165,171,172,173,174,175... 直到 928)

```c
// 当前代码:
save[savei][0] = Channel;   // savei 未在任何文件声明
save[savei][1] = SendResult;
savei++;
if (savei > 99) savei = 0;

// 链接器报错: undefined symbol "_savei"
```

**修复:** 在 `inc/MDecode.h` 的全局变量声明区 (约第 36 行附近) 添加:
```c
unsigned int savei = 0;
```

---

### C3. `NCount` 变量从未声明

**文件:** `inc/MDecode.h:1019`

```c
NCount = NCount - 1;   // NCount 从未在任何文件声明
```

**修复:** 添加 `static unsigned int NCount = 0;`

---

### C4. 操作符优先级 Bug — `Sump=Sump-Result&1` 缺少括号

**文件:** `inc/MDecode.h:873` (DecodeDB 函数)

```c
// 当前代码 (错误):
Sump=Sump-Result&1;
// C 语言运算符优先级: '-' 高于 '&'
// 实际计算: Sump = (Sump - Result) & 1   ← 含义完全不同!
// 意图:     Sump = Sump - (Result & 1)    ← 减去 Result 的最低位

// 对比正确写法 (DecodeDN:337 和 DecodeUP:666):
Sump-=Result&1;   // '-=' 优先级低于 '&', 计算正确
```

**故障场景:** DecodeDB 溢出恢复路径中 `Sump` 被算成 `(Sump - Result) & 1` (结果为 0 或 1)，奇偶校验判断 `(Sump&1) != (Result&1)` 完全错误。可能接受无效帧或拒绝有效帧。

**修复:**
```c
Sump -= Result & 1;   // 与 DecodeDN/DecodeUP 保持一致
```

---

### C5. `save[100]` 数组越界写入 — 检查在写入之后

**文件:** `inc/MDecode.h:161-165` (及 24 处重复)

```c
// 当前代码 (错误顺序):
save[savei][0] = Channel;   // savei==100 时 → save[100][0] 越界!
save[savei][1] = SendResult; // savei==100 时 → save[100][1] 越界!
savei++;
if (savei > 99) savei = 0;   // 检查在写入之后, 太晚了!

// save 声明为: unsigned int save[100][2];  // 有效索引: 0~99
```

**修复:**
```c
if (savei >= 100) savei = 0;   // 先检查
save[savei][0] = Channel;       // 再写入
save[savei][1] = SendResult;
savei++;
```

---

### C6. 栈溢出 — `ReceiveCommand()` 中 9KB 局部数组

**文件:** `src/ADAcquisition.c:563-565`

```c
void ReceiveCommand()
{
    unsigned short Frame_Buf[256] = {0};      // 256×2 = 512 字节
    unsigned short Cmd_Lth[256][16] = {0};    // 256×16×2 = 8192 字节
    // 小计: ~9KB 仅这两个数组
    // C6748 DSP 默认栈: 通常 4KB~8KB → 确定性的栈溢出!
```

**故障场景:** 函数一被调用，栈指针越过栈底，覆盖堆、全局变量或上级调用帧。返回地址被破坏 → 崩溃。全局变量被破坏 → 静默数据损坏。

**修复 (选其一):**
```c
// 方案1: 移到静态存储区
static unsigned short Frame_Buf[256];
static unsigned short Cmd_Lth[32][16];  // 实际 j 通常 < 10, 32 足够

// 方案2: 使用 #pragma 放到大内存段
#pragma DATA_SECTION(Cmd_Lth, ".far")
static unsigned short Cmd_Lth[256][16];
```

---

### C7. EDMA3 寄存器宏缺少 `volatile` 限定符

**文件:** `inc/MemoryDef.h:99-119`

```c
// 当前代码 (缺少 volatile — 编译器可能优化掉寄存器操作):
#define EDMA3_0_ESR    *(uint32_t *)0x01C01010
#define EDMA3_0_EECR   *(uint32_t *)0x01C01028
#define EDMA3_0_IESR   *(uint32_t *)0x01C01060
// ... 全部 12 个 EDMA3_0_* 和 EDMA3_1_* 宏

// 对比 CS3/CS4 宏正确使用了 volatile:
#define CS4_EP2USB_READDATA  (volatile signed short *)0x64000000  // ✓
```

**故障场景:** 编译器优化掉 UartDMAConfig() 中的连续 EDMA 寄存器清除操作 (行 532-537)，或重排 DMA 通道使能操作 (行 552)。

**修复:**
```c
#define EDMA3_0_ESR    (*(volatile uint32_t *)0x01C01010)
#define EDMA3_0_EECR   (*(volatile uint32_t *)0x01C01028)
// ... 全部改为 volatile
```

---

### C8. DDR2 SDCR BOOTUNLOCK 位操作永远无法置位

**文件:** `src/C6748.c:57`

```c
// 当前代码 (错误):
DDR->SDCR &= ((DDR->SDCR & 0xFF0FFFFF) | 0x00800000);
//            ^^^
// &= 只能清除位, 不能置位!
// 若 BOOTUNLOCK (bit 23) 原本为 0:
//   (原值 & 0xFF0FFFFF) | 0x00800000 → bit23 = 1
//   原值 & 结果 → 1 & 0 = 0 → BOOTUNLOCK 保持为 0!

// 后果: 后续对 SDTIMR1 (行 70) 和 SDTIMR2 (行 73) 的写入
// 被 DDR 控制器硬件忽略 (寄存器被锁定)
```

**修复:**
```c
DDR->SDCR = (DDR->SDCR & 0xFF0FFFFF) | 0x00800000;  // 用 = 不是 &=
```

---

### C9. 错误处理全部为死代码 — 初始化失败静默忽略

**文件:** `src/C6748.c:28,88-91` | `src/C6748.c:133-166,168-178` | `main_io.c:6-8`

```c
// init_ddr2(): rtn 始终为 0, 永远不会返回 ERR_INIT_FAIL
uint32_t rtn = 0;         // 初始化后从未被修改
// ... VTP 校准、PSC 转换、DDR 使能 全部不检查返回值 ...
if (rtn)                  // 死代码, rtn 恒为 0
    return (ERR_INIT_FAIL);
else
    return (ERR_NO_ERROR);

// init_psc(): 无条件返回 ERR_NO_ERROR
// init_clocks(): 无条件返回 ERR_NO_ERROR
// config_pll0/pll1(): 无条件返回 ERR_NO_ERROR

// main_io.c: 丢弃所有返回值
C6748_init();   // 返回值被忽略
init_ddr2();    // 返回值被忽略
```

**附带问题:** 所有忙等循环都没有超时保护:

```c
// C6748.c:49 — VTP 校准永远挂死
while (!CHKBIT(VTPIO_CTL, 0x00008000)) {}  // 无限循环

// C6748.c:115,127-128 — PSC 转换永远挂死
while (CHKBIT(psc->PTSTAT, in_domain)) {}

// C6748.c:226,236 — PLL GO 操作永远挂死
while (CHKBIT(PLL0->PLLSTAT, GOSTAT)) {}
```

**修复:**
```c
// 示例: 加超时
uint32_t timeout = 1000000;
while (!CHKBIT(VTPIO_CTL, 0x00008000) && --timeout) {}
if (timeout == 0) return ERR_TIMEOUT;
```

---

### C10. 变量 `j` 重用破坏子命令循环

**文件:** `src/ADAcquisition.c:775`

```c
// 外层循环: j = 从 TLV 解析出的子命令总数
for (i = 0; i < j; i++)       // ← j 控制外层循环次数
{
    switch (Cmd_Lth[i][0])
    {
        case 0x06:
            // 内层循环: j 被重新用作数据索引!
            for (j = 0; j < Cmd_Lth[i][1]; j++)   // ← j 被覆盖!
                *(CS3_SET_300HZ) = Cmd_Lth[i][2+j];
            break;
    }
}
// 内层循环结束时 j == Cmd_Lth[i][1] (数据长度)
// 外层循环条件 i < j 现在完全错误 → 循环提前退出或访问未初始化数据
```

**修复:**
```c
unsigned short k;
for (k = 0; k < Cmd_Lth[i][1]; k++)
    *(CS3_SET_300HZ) = Cmd_Lth[i][2 + k];
```

---

## 高 (HIGH) <a id="高-high"></a>

> 在特定条件下会导致故障：配置依赖、信号噪音、边界输入

---

### H1. `Initial()` 向 FPGA 写入错误的通道配置 (复制粘贴错误)

**文件:** `inc/syn.h:139-145`

```c
// 当前代码 (错误):
*(CS3_SET_SYN) = Par_Frame.SynWide;
*(CS3_SET_SYN) = Par_Frame.SynChannel;
*(CS3_SET_SYN) = Par_Frame.SnoicWide;
*(CS3_SET_SYN) = Par_Frame.SynChannel;     // ← 应为 SnoicChannel
*(CS3_SET_SYN) = Par_Frame.PluseWide;
*(CS3_SET_SYN) = Par_Frame.SynChannel;     // ← 应为 PulseChannel

// 对比正确版本 (syn.h:690-695, SYNFRAME case 1):
*(CS3_SET_SYN) = Par_Frame.SynWide;
*(CS3_SET_SYN) = Par_Frame.SynChannel;
*(CS3_SET_SYN) = Par_Frame.SnoicWide;
*(CS3_SET_SYN) = Par_Frame.SnoicChannel;   // ← 正确
*(CS3_SET_SYN) = Par_Frame.PluseWide;
*(CS3_SET_SYN) = Par_Frame.PulseChannel;   // ← 正确
```

**故障场景:** 调用 `Initial()` 后，FPGA 的声波通道和脉冲通道寄存器接收到错误的值 (SynChannel 被写入 3 次)。正确的 SnoicChannel 和 PulseChannel 未能送达 FPGA，导致信号路由错误。

**修复:**
```c
*(CS3_SET_SYN) = Par_Frame.SnoicChannel;   // 第 142 行
*(CS3_SET_SYN) = Par_Frame.PulseChannel;   // 第 144 行
```

---

### H2. 有符号/无符号算术错误 — RdIndexCnt 误递增

**文件:** `inc/syn.h:503-508`

```c
// LastPeak.Index 是 signed int, 可被设为负值 (syn.h:508):
LastPeak.Index = -(LastPeak.PreWide - 100);   // 例如: -400

// syn.h:503: unsigned int + 负的 int → int 提升为 unsigned
// (unsigned int)1000 + (int)(-400) = (unsigned int)1000 + (unsigned int)(-400)
// = 1000 + 4294966896 = 4294967896 > 0x7FFFFF → RdIndexCnt 错误递增!

if ((Par_DDR.RdIndex + LastPeak.Index) > 0x7fffff)  // 永远为真 (负值情况)
{
    RdIndexCnt = RdIndexCnt + 1;   // 错误! 实际指针是往后移
}
```

**故障场景:** 同步头回退导致 `RdIndexCnt` 额外递增 1，后续 Adjust 计算多加了 8MB，同步彻底错误。

**修复:**
```c
if (LastPeak.Index < 0) {
    if ((unsigned int)(-LastPeak.Index) > Par_DDR.RdIndex) {
        if (RdIndexCnt > 0) RdIndexCnt--;
    }
} else {
    if ((Par_DDR.RdIndex + LastPeak.Index) > PAR_AND) {
        RdIndexCnt++;
    }
}
Par_DDR.RdIndex = (Par_DDR.RdIndex + LastPeak.Index) & PAR_AND;
```

---

### H3. Dbuf[1500] 缓冲区溢出 (取决于配置)

**文件:** `inc/syn.h:250-262, 350-362`

```c
short Dbuf[1500];   // 1500 个 short = 3000 字节

// CAPSYN subpro 0 (syn.h:438):
Par_DDR.DealLth = Par_Syn.SynP_Wide + 1000;
// 若 SynP_Wide > 500 → DealLth > 1500 → memcpy 写越界

// CNT subpro 0 (syn.h:978):
Par_DDR.DealLth = 1000 + Par_Cnt.PulseWide;
// 若 PulseWide > 500 → DealLth > 1500 → memcpy 写越界
```

**修复:**
```c
// 选项1: 扩大 Dbuf
short Dbuf[3000];  // 覆盖 SynP_Wide 最大可能值

// 选项2: 运行时钳位
if (Deal_Lth > 1500) Deal_Lth = 1500;

// 选项3: 编译期断言
_Static_assert(1500 >= MAX_SynP_Wide + 1000, "Dbuf too small");
```

---

### H4. `p_MSbuf = -Mlastlth` — 负值赋给 unsigned 变量

**文件:** `inc/MDecode.h:1002`

```c
unsigned long int p_MSbuf = 0;   // 无符号类型

// MDec() state 3 (行 997-1003):
if (p_MSbuf < Mlth)              // p_MSbuf == 0 (行 1020 刚设为 0)
{
    Mlastlth = Mlth - p_MSbuf;   // Mlastlth = Mlth - 0 = Mlth (>0)
    // ...
    p_MSbuf = -Mlastlth;          // 负值 → unsigned 绕回为 ~4GB!
}

// 下一次 MDec(): (10485760 - ~4GB) > 1024 → 无符号下溢 → 错误进入 else 分支
```

**故障场景:** 缓冲区回绕后，MDec() 状态机永远卡在错误的状态 2→3 循环，解码停止工作。

**修复:** 重新设计回绕逻辑。不要给 unsigned 变量赋负值。

---

### H5. `DecodeData[1024]` 无边界检查 — 溢出静默发生

**文件:** `inc/MDecode.h:148,238,344,474,575,681,888,1327` (8 处写入)

```c
unsigned short DecodeData[1024] = {0};
unsigned int DecodeCount = 0;

// DecodeCount 单调递增, 从未重置为 0
DecodeData[DecodeCount] = Result;   // DecodeCount >= 1024 → 越界!
DecodeCount++;
```

**修复:** 每次写入前检查:
```c
if (DecodeCount >= 1024) {
    // 选项: 回绕 / 触发消费者读取 / 丢弃
    DecodeCount = 0;
}
DecodeData[DecodeCount++] = Result;
```

---

### H6. DecodeDB 缺少正常的帧完成逻辑

**文件:** `inc/MDecode.h:748-868`

DecodeDB 的状态机 (Type_0L/0H/1L/1H) 中没有明确的帧完成输出路径。只在 `Decode_i > 16` 溢出时才输出帧 (行 871-941)。新的帧头检测 (Type_Head) 也不输出上一帧。

**故障场景:** DecodeDB 模式 (workmode==3) 下，解码出的帧可能永远不会被写入 `DecodeData[]`。

**修复:** 在帧头检测 (Type_Head → Type_Byte0) 中加入帧输出逻辑，或在 Type_0L/1L 到达 16 位时输出。

---

### H7. `uint8_t temp` 截断 16 位 USB 标志寄存器

**文件:** `src/ADAcquisition.c:50,93-94`

```c
// ADAcquisition(): 局部变量
register uint8_t temp = 0;            // 8 位

temp = *(CS4_EP2USB_READFLAG);        // 读 16 位硬件寄存器 → 高 8 位丢失!
if ((temp & 0x4) == 0x4) ...

// 同时 syn.h:28 定义了同名的 32 位全局变量
static unsigned int temp = 0;         // ReceiveCommand() 中正确使用
// 同名不同型 → 维护隐患
```

**修复:** 将局部变量改为 `uint16_t` 并重命名避免影子变量:
```c
uint16_t usb_flag = *(CS4_EP2USB_READFLAG);
if (usb_flag & 0x4) ...
```

---

### H8. 空延时循环可被编译器优化掉

**文件:** `src/C6748.c:205,220,238,241,269,281,296,299`

```c
for (i = 0; i < 4; i++) {}                           // 可能被删除
for (i = 0; i < PLL_STABILIZATION_TIME; i++) {;}     // 2000 次循环 → 被删除
for (i = 0; i < PLL_LOCK_CYCLES; i++) {}             // 2400 次循环 → 被删除
```

C 编译器优化 (≥ -O2) 可以合法删除没有副作用的空循环。PLL 稳定时间、PLL 锁定时间等关键延时消失。

**修复:**
```c
volatile uint32_t delay;
for (delay = 0; delay < PLL_LOCK_CYCLES; delay++) { }
// 或使用硬件定时器
```

---

### H9. uPP DMA 未停止就重新配置

**文件:** `src/ADAcquisition.c:665-670` | `inc/syn.h:798-805`

```c
// 采集重启动时:
UPP->UPPCR &= ~(0x00000010);   // 清除 SOFT bit, 但不清 EN bit
UPPCHA_init();                   // 重配 uPP 寄存器
UPP->UPID0 = ...;               // 重写 DMA 描述符 ← DMA 可能还在运行!
UPP->UPID1 = ...;
UPP->UPID2 = ...;
UPP->UPPCR |= 0x08;            // 重新使能
```

**故障场景:** DMA 正在传输时读到半更新的描述符 → 传输到错误地址 → 内存损坏。

**修复:** 先禁能 DMA (UPPCR.EN=0)，等待传输完成，再更新描述符。

---

### H10. USB 缓冲区 `usb_buffer` / `usb_plusebuffer` 无上限检查

**文件:** `inc/MemoryDef.h:42-45` | `inc/syn.h:868-871,939,1000-1014` | `inc/syn.h:377,390`

```c
unsigned short usb_buffer[1024*30] = {0};        // 30720 个元素
unsigned short usb_plusebuffer[1024*20] = {0};   // 20480 个元素

// usbcnt 跨多个 DealCBL 周期累加, 仅在发送 128-word 块时才 "压缩"
usbcnt += State_Tab[Tab_Index][1];   // State_Tab 值可由上位机配置!

// 若 USB 主机接收慢或 State_Tab 配置过大 → 溢出
```

**修复:** 每次递增前检查:
```c
if (usbcnt + data_len > 30720) {
    usbcnt = 0;  // 或丢弃数据, 或触发错误恢复
}
```

---

### H11. `peak_buf[75]` 和 `up_or_dn[75]` 容量不足

**文件:** `inc/MDecode.h:1145-1208`

```c
short peak_buf[75];    // 最多 75 个峰
short up_or_dn[75];
// index 从 0 开始, 每检出一个峰 +1, 无边界检查
// 噪音信号可产生远超 75 个过零点
```

**修复:**
```c
if (index >= 75) break;   // 在 index++ 的两个位置加上限检查
```

---

### H12. 错误恢复时 `usbcnt` / `sonicn` 未清理

**文件:** `inc/syn.h:798-816`

```c
// SYNFRAME 失锁恢复:
usbplusecnt = 0;
usbpluseflag = 0;
// usbcnt 和 sonicn 被注释掉未清理!
// sonicn=0;
// usbcnt=0;   ← 注释掉了!
```

**故障场景:** 失锁前 `usbcnt` 已有数据，恢复后新数据追加到旧数据后面，上位机收到混杂的损坏数据。

**修复:** 取消注释或添加:
```c
usbcnt = 0;
sonicn = 0;
```

---

## 中 (MEDIUM) <a id="中-medium"></a>

> 在特定场景 (边界配置、信号条件、长时间运行) 下会出问题

### M1. `PeakBuf[1]` 在只有 1 个峰时被访问
**文件:** `inc/syn.h:510`
```c
// GetSyn() 返回 true 时 cnt 可能为 1
Var_Peak.Begin_I = PeakBuf[1] - PeakBuf[0];  // PeakBuf[1] 未初始化!
```
**修复:** 加 `if (cnt >= 2)` 保护

### M2. Adjust 计算 32 位整数溢出
**文件:** `inc/syn.h:534,543,546`
```c
(RdIndexCnt - 1) * 8388608   // RdIndexCnt > 512 时溢出 signed 32-bit
```
**修复:** 使用 `unsigned long long` 乘法

### M3. `Tab_Index` 无边界检查 (<100)
**文件:** `inc/syn.h:562,707,843,941,961,1021,1047` (8 处递增 + REPEAD 间接跳转)
**修复:** 每次使用前加 `if (Tab_Index >= 100) Tab_Index = 0;`

### M4. `usbplusecnt` 无上限检查
**文件:** `inc/syn.h:364-399`
**修复:** 添加 `if (usbplusecnt + nn >= 20480) break;`

### M5. USB FIFO 忙等超时值错误
**文件:** `src/ADAcquisition.c:576-588, 600-612`
```c
while ((temp & 0x4) != 0x4) {
    if (d == 1000) {   // 1000 次循环 @300MHz ≈ 3μs — 太短!
```
USB 传输延迟可达毫秒级。1000 次迭代作为超时完全不现实。

### M6. 命令 FIFO 读取无回滚机制
**文件:** `src/ADAcquisition.c:567,589-595`
```c
Cmd_Type = *(CS4_EP2USB_READDATA);    // 先读了 2 个 word
Frame_Lth = *(CS4_EP2USB_READDATA);
if (Frame_Lth > 256) { return; }       // 格式错误 → 返回, 但 FIFO 队列已损坏
```
**修复:** 先验证再消费，或错误时复位 USB FIFO。

### M7. `DecodeData` 消费与生产不同步
**文件:** `inc/MDecode.h:67`
`DecodeCount` 只增不减。若上位机读取速度赶不上解码速度，数据丢失。

### M8. 多个全局变量未初始化
**文件:** `inc/MDecode.h:61-78`
`HeadCount`, `Decode_i`, `Sump`, `Result`, `LastTime`, `Old[16]`, `TempCount` 等未显式初始化。
**修复:** 在声明时初始化。

### M9. `TCCountData[64]` — TCNum 无上限
**文件:** `inc/MDecode.h:1049-1093`
每个 PeakCount 调用最多产生 4 个条目，但不会在所有调用之间自动排空。

### M10. `Gate_Slop` 参数从未使用
**文件:** `inc/syn.h:159`
`Getpeak()` 接受 `Gate_Slop` 参数但函数体中从未引用。
**修复:** 如果不需要就移除该参数。

### M11. PINMUX_EMIFA_NOR_MASK_1 与实际写入值不匹配
**文件:** `inc/RegValDef.h:8-10`
```c
#define PINMUX_EMIFA_NOR_MASK_1  (0x0F00000F)   // 只清除 nibble 0 和 6
#define PINMUX_EMIFA_NOR_VAL_1   (0x11111111)   // 试图设置 nibble 0,1,2,3,6
// nibble 1,2,3 可能未先清除
```

### M12. 脉冲极性检测用中点值而非峰值
**文件:** `inc/syn.h:408`
```c
if (Dbuf[PeakBuf[n]] > 0)   // PeakBuf 存的是过零点中点位置, 不是峰值!
```
**修复:** 在峰值检测时存储实际极值。

### M13. MDec() 回绕逻辑整体混乱
**文件:** `inc/MDecode.h:979-1023`
State 2/3 转换中 `p_MSbuf` 先被设为 0 (行 1020)，然后用 `p_MSbuf < Mlth` (行 997) 作为条件 — 这个条件永远为真。回绕边界数据处理有系统性错误。

---

## 低 (LOW) <a id="低-low"></a>

> 代码质量问题：可维护性、效率、代码异味

### 简化与清理

| # | 文件:行 | 问题 |
|---|---------|------|
| L1 | ADAcq.c:97-113,144-156,180-215,640-645 | ~100 行被注释的调试/废弃代码块 |
| L2 | ADAcq.c:24 | `cmdbuf[1024]` 声明但从未使用 (所有写入都被注释)，浪费 2KB |
| L3 | ADAcq.c:280 | `EDMA_init()` 函数名与驱动库的 `EDMA3Init()` 冲突 |
| L4 | syn.h:28 | `static unsigned int temp` 声明但从未使用 |
| L5 | syn.h:757-758 | `Par_Frame.Adjust=0;` 后立即被覆盖，多余 |
| L6 | syn.h:200+ 行 | 被注释的 USB debug 输出代码 (~200 行) |
| L7 | MDecode.h:145-146 等 | 被注释的 `fprintf` / `WTC_DECODE` 等调试代码 |

### 代码重复

| # | 文件 | 重复内容 |
|---|------|----------|
| L8 | syn.h:250-262, 348-362, 887-903 | 环形缓冲区 memcpy 模式重复 3 次 |
| L9 | syn.h:238-247, 337-346, 874-883 | uPP DMA 重配置模式重复 3 次 |
| L10 | syn.h: 9 处 | RdIndex 回绕检查 `if(>0x7FFFFF) RdIndexCnt++` 重复 9 次 |
| L11 | MDecode.h | ToolEn 输出分发 switch 块重复 9 次 (~40 行×9) |
| L12 | MDecode.h | `save[]` 环绕写模式重复 24 次 |
| L13 | MDecode.h | `save[]` 排空到 `DecodeData` 的嵌套循环重复 4 次 |
| L14 | MDecode.h | DecodeDN/DecodeUP 结构几乎完全相同 (可参数化合并) |

### 头文件函数定义

| # | 文件 | 内容 |
|---|------|------|
| L15 | syn.h:109-145 | `Initial()` 定义在头文件中 |
| L16 | syn.h:155-224, 230-314, 316-425, 428-1059 | `Getpeak()`, `GetSyn()`, `Cnt_Pulse()`, `DealCBL()` 全部在头文件中 |
| L17 | MDecode.h:96-1339 | `DecodeDN()`, `DecodeUP()`, `DecodeDB()`, `MDec()`, `PeakCount()` 等在头文件中 |
| L18 | RegValDef.h:98-109 | `INVERSE_TPn()`, `SET1_TPn()`, `CLR_TPn()` 在头文件中 |

**修复:** 将函数体移到 `.c` 文件，头文件只保留声明。或加 `static inline` (仅适用于小函数)。

### 其他低优先级

| # | 文件:行 | 问题 |
|---|---------|------|
| L19 | RegValDef.h:92 | `SET_TPn[6]` 和 `SET_TPn[7]` 为 0，操作不可见无效果 |
| L20 | RegValDef.h:98 | 参数 `char n` 应为 `unsigned char` 并加边界检查 |
| L21 | MemoryDef.h:15-16 | `true`/`false` 已由 Types.h 定义 |
| L22 | MemoryDef.h:18-40 | CS3/CS4 指针应为 `unsigned short *` 而非 `signed short *` |
| L23 | MemoryDef.h:127-129 | PaRAM 结构体用指针类型存硬件地址 (移植到 64-bit 会出错) |
| L24 | MDecode.h:1098 | `unsigned short DCnt=1` 声明在 while 循环体内 (应外提) |
| L25 | C6748.c:32-33 | CLK2XSRC 注释说"set DDR 2x clock source"，但代码选择 PLL1 而不是 PLL0 |
| L26 | main_io.c:9 | `int main(void)` 缺少 `return 0;` |

---

## 问题统计 <a id="统计"></a>

| 严重性 | 数量 | 影响 |
|--------|------|------|
| **严重 (CRITICAL)** | **10** | 系统崩溃、链接错误、数据损坏 |
| **高 (HIGH)** | **12** | 特定条件下功能故障 |
| **中 (MEDIUM)** | **13** | 边界条件问题 |
| **低 (LOW)** | **16** | 代码质量/可维护性 |
| **总计** | **51** | |

### 建议修复顺序

| 优先级 | 问题编号 | 说明 |
|--------|----------|------|
| **P0 (立即)** | C1, C2, C3, C4, C5 | DMA 死码、未声明变量、运算符优先级、数组越界 |
| **P1 (紧急)** | C6, C7, C8, C9, C10 | 栈溢出、缺少 volatile、DDR 初始化错误 |
| **P2 (尽快)** | H1, H2, H3, H4, H5, H6 | 复制粘贴错误、缓冲区溢出、解码逻辑缺陷 |
| **P3 (计划内)** | H7~H12, M1~M13 | 未初始化变量、边界检查、竞态条件 |
| **P4 (持续改进)** | L1~L26 | 代码清理、重构、消除重复 |

---

*审查日期: 2026-07-16 | 审查范围: 全部 12 个 .c 文件 + 9 个 .h 文件 + main_io.c*
