把 3 张 AI 交流截图放到这个目录，文件名必须是：

    ai-1.png    方案讨论：两种独立检查怎么设计
    ai-2.png    代码审查：static 变量被 -O2 常量折叠，导致 .data 段为 0
    ai-3.png    排坑：QEMU 的 UART 不建模 TXBF，轮询要加超时

要求（题目原文）：
  - 必须真实，不得伪造；
  - 完整展示本人提出的思路、判断或改进方案，以及 AI 的回复；
  - 要能看出"独立思考"，不是单纯复制 AI 的答案。

截图方法：
  Win + Shift + S  →  框选对话区域  →  粘贴到画图/截图工具  →  另存为 PNG。

放好之后执行：
  git add screenshots/
  git commit -m "docs: 补充 3 张真实 AI 交流截图"
  git push
