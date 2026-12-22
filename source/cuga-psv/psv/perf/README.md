# Cuga-PSV 性能分支

所有命令从项目根执行。没有安装或发送按键的工具。以下步骤不应覆盖已有回放目录。只在本机保留自有文件。

## 复算

- Python 3.14。stats.py 接受 errors.log 与帧号闭区间。session.py 另外接受 --bridge 和 --ppm，分别报告性能行覆盖缺口、内存样本、图像大小/哈希/颜色、会话告警和 PCM 汇总。手工按场景分窗，不凭调用数推断雪山或双怪。无 perf 时保留空值。音频队列和告警为整份日志的内容。
- prepare.py 从 fp215 生成矩阵准备分支和 PC 页内 ABBA 比较。lanes.py 加两路有序翻译。stress.py 只对工作线程重送已捕获的 PC 几何组。meter.py 生成未来 ARM 计时版。ARM 独立对象分别由 arm.ps1、lane_arm.ps1、meter.ps1 编译。后两者引用 lane_renderer.hpp 或 measured_renderer.hpp。工作目录里的 psv_media.cpp 和 vita_renderer.hpp 是单路基线副本。
- PC 按序调用 node 的 build.cjs、lanebuild.cjs、stressbuild.cjs，仅编译媒体单元并链接现存的 no-contraction PC 对象。用 run.cjs、lanerun.cjs 或 stressrun.cjs 加新的 pr182 开头目录名，固定 RTC。cross.py vfixnew1 后跟去掉 pr182 的目录名。严禁重建或清理私有 AOT 库。
- results.py、laneresults.py、budget.py 读取本次 PC 输出。页面对比计时不含真实 GPU。单路与双路比较时间含复制、生产者阻塞和批次计数回调，指令流摘要核验单独执行。stress.py 含额外时钟开销，不能将两组不同模式相减当作绝对探针开销。所有墙钟统计用毫秒，P95 取最近秩。ARM 探针为微秒。
- 长选人场景额外参数为 615-645-8,1077-1097-2000,1641-1650-2000,1731-1740-2000 和 2049。仅为本机已有离线回放输入。

## 用户任务时的采集

仅在用户通知准备测试时启动 observe.py OUT，使用从未存在的本地目录，在任务开始前建立基线。持续到用户通知结束，本地 Ctrl-C 或创建 OUT/STOP 停止。未提供设备写入、触发截图、按键或重启功能。无须向用户索取存档或路线。

每次只读两份日志与 PPM 目录，变更时保存完整快照，保留断连事件。首批旧文件排除，后续只读取列表发生变化或由新 capture 日志指明的 PPM。轮询间隔 12 秒，FTP 会占带宽，日志缓冲或同名覆盖可能丢失画面。若一份日志跨多个会话，先拆单个会话。未生成截图不等于黑屏。

## 设备门槛

保持 1.91。size.py 仅检查离线段一致性。压缩包仍约 32 MB，未证明启动峰值，未授权批量上传。本目录不包含设备安装器。未来需要独立确认设备空闲、已安装和回退字节、用户数据双读备份、可验证退出和恢复路径，先比较 CPU 参考再测 WVP。编译对象不构成可交付的设备测试版。
