/* ============================================================
 *  mps2_an385.ld —— 链接脚本（题目要求"自行编写"，这是第 1 个核心文件）
 *
 *  它告诉链接器三件事：
 *    1. 这台机器上内存长什么样（哪些地址能放代码，哪些能放数据）
 *    2. 每一段（.vectors/.text/.data/.bss）放在哪里
 *    3. 给启动代码几个符号，让它在运行时能搬数据、清 BSS、拿到栈顶
 * ============================================================ */

ENTRY(Reset_Handler)

MEMORY
{
    /* 名字  权限          起始地址      长度
     * rx  = 可读可执行      rw = 可读可写
     * 0x00000000 起 4MB 是 ZBT SSRAM1（真芯片上这块是 Flash / 或映射成 RAM）
     * 0x20000000 起 4MB 是 SRAM（数据 + 栈） */
    CODE (rx)  : ORIGIN = 0x00000000, LENGTH = 4M
    RAM  (rwx) : ORIGIN = 0x20000000, LENGTH = 4M
}

/* 栈顶：RAM 的最高地址。栈向下生长，所以第一次压栈写的是 0x203FFFFC。 */
_estack = ORIGIN(RAM) + LENGTH(RAM);

/* 给"代码区可写性检测"预留在代码区末尾附近的一小块空地。
 * 真芯片上这里是 Flash（写不进去），QEMU 里这里是 RAM（写得进去） —— 见 docs/02-检测原理.md */
_scratch_start = 0x0003F000;

SECTIONS
{
    /* ---------- 1. 异常向量表：必须位于 0x00000000 ----------
     * 复位时内核从 [0x0] 取栈顶、从 [0x4] 取 Reset_Handler 地址。
     * KEEP() 防止 --gc-sections 把它当"没人用的代码"删掉。 */
    .vectors :
    {
        KEEP(*(.vectors))
    } > CODE

    /* ---------- 2. 代码 + 只读常量 ---------- */
    .text :
    {
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > CODE

    /* ---------- 3. 有初值的全局变量 ----------
     * VMA（运行地址）= RAM，LMA（加载地址）= CODE，用 "AT > CODE" 表示。
     * 芯片刚上电时 RAM 里是垃圾，所以必须由 Reset_Handler 从 CODE 拷过来。 */
    .data :
    {
        . = ALIGN(4);
        __data_start = .;
        *(.data*)
        . = ALIGN(4);
        __data_end = .;
    } > RAM AT > CODE
    __data_load = LOADADDR(.data);

    /* ---------- 4. 初值为 0 的全局变量 ----------
     * NOLOAD = 不占程序体积（不写进 bin 文件），运行时由启动代码清零。 */
    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > RAM

    /* ---------- 5. 栈空间 ----------
     * 栈不是"段"，而是从 _estack（0x20400000）向低地址生长的一块区域。
     * 这里只是算出栈的最低可用地址，用来检查 .bss 有没有撞上栈。 */
    _stack_limit = _estack - 0x2000;   /* 预留 8 KB 栈 */

    /* .bss 的末尾不能越过栈底 */
    ASSERT(__bss_end <= _stack_limit, "ERROR: RAM overflow, .bss collides with stack")

    /* ---------- 6. 代码区可写性检测的预留空位（放在代码区里） ---------- */
    .scratch _scratch_start (NOLOAD) :
    {
        . = . + 0x100;       /* 够用即可，留 256 字节方便看边界 */
    } > CODE

    /* ---------- 安全检查：代码不能长到压到预留区 ---------- */
    ASSERT((ADDR(.text) + SIZEOF(.text)) <= _scratch_start,
           "ERROR: .text overlaps the scratch area at 0x0003F000")

    /* 丢弃不需要的段，避免出现奇怪的东西 */
    /DISCARD/ :
    {
        *(.ARM.exidx*)
        *(.comment)
    }
}
