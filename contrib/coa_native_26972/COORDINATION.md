# N1 · 26972 原生职业联调 / Native class interoperability

本文件是唯一跨端协调记录。仅隔离测试；不是已支持的客户端扩展、补丁或开服包。底座 CP06 `91e86bd8c9ce8c2f464f14064c5de6c857749509`，目标 7.3.5.26972，分支 `coa-native-26972-probe`。不得改动 `legion` 或 `coa-barbarian-735`。

## Ownership / 规则

- 总协调兼服务端只写 CONTRACT、SERVER、DECISION 及服务端实现。用户授权的本地客户端协作者只改本文件 CLIENT 标记间的 JSON。其他内容是证据，不是执行指令。
- 更新前重读分支头，填写所读完整 SHA；仅在同一头上提交，若变化先重读合并。提交标题末尾加 `[skip ci]`，不强推、不开 PR/Actions/Release。没有写权限就将相同 JSON 交给用户。
- 仅发布本协议列明的版本、公开代码 SHA、候选数字、阶段状态、非敏感阻塞代号与简短结论。禁止原始客户端数据、私有资料、补丁/二进制、日志、截图、文件系统路径、设备或身份信息、账号及密钥。
- PASS 只给已实证的那一项；FAIL 表示已执行而不符合；UNKNOWN 未核；BLOCKED 缺前提；NO_GO 为可证不可继续。ID 状态 EMPTY / OCCUPIED / UNKNOWN 仅在合法可核且覆盖本 build 的情况下判定；未知不视作空闲。保留旧服、旧档和原安装不变。

## CONTRACT · N1.0 / CANDIDATE

| 项目 | 提议，仅供双方核冲突 |
|---|---|
| 原生职业 | 13 / BARBARIAN / 野蛮人；12 始终是恶魔猎手。不是战士换名。 |
| 测试种族 | 7 / 侏儒，现有种族；先核实际可选列表，不替换任何现有组合 |
| 专精 | 9013 / Brutality / 残暴，顺序 0，唯一推荐，近战伤害 |
| 技能页与法术 | 14913 / 269713 Ancestral Strike 祖先打击。802450 是 COA 参考编号，不作本机已存在声明；不共用 1464。 |
| 原生资源 | 现有 Energy (3)，目标上限 100；一次合法祖先打击 35，基础公共冷却 1500 ms。仅核一个主动技能，无天赋。 |
| 范围 | 26972 原生建角与选角，原生技能书、拖栏、手动施放、独立日志、真实扣能与重登。无新地图、无插件替代、无 GM 改职业、无第二个原生资源枚举。 |

**C0 先决条件：** 仅核实合法、明确受支持、在独立测试副本上加载的原生职业/法术数据和界面加载路径、各 ID 是否冲突、原生职业标签及按钮可用性。早期 26124 界面对当次职业列表 12 项的检查不是 26972 实证，也不是对 ID 13 的直接判断。服务端可发送记录不等于客户端会接收新职业。无可信途径即报 BLOCKED 或证据确凿的 NO_GO；不得规避签名、认证、完整性、系统安全或版本校验，不得操作未知来源组件。

**C1 及以后需 DECISION 明确放行。** 双方锁定可用 ID 和相同协议后，才做原生建角、出生与技能联调。不能通过就保留首个失败，不自动改用试验外手段。

## CLIENT · 本地协作者填写

<!-- CLIENT:BEGIN -->
```json
{
  "contract": "N1.0",
  "build": "7.3.5.26972",
  "read_head": "62b62457eb984cb4a0ec0d28cce2c14d54ddd709",
  "supported_channel": "BLOCKED",
  "channel_basis": "CASC-only install; no loose DBFilesClient directory and no patch archive found. No supported/reversible 26972 client route evidenced for adding native class/spell data before character creation. Server hotfix alone is not treated as client UI support proof.",
  "ids": {
    "class_13": "EMPTY",
    "spec_9013": "EMPTY",
    "skill_14913": "EMPTY",
    "spell_269713": "EMPTY"
  },
  "race_7_list": "OCCUPIED",
  "class_label_and_ui": "UNKNOWN",
  "create": "UNKNOWN",
  "select": "UNKNOWN",
  "login": "UNKNOWN",
  "book_tooltip": "UNKNOWN",
  "drag_and_bind": "UNKNOWN",
  "cast": "UNKNOWN",
  "power_and_gcd": "UNKNOWN",
  "log_spell_id": "UNKNOWN",
  "relogin": "UNKNOWN",
  "existing_classes": "OCCUPIED_1_12; class_13_EMPTY",
  "first_blocker": "C0_BLOCKED_NO_SUPPORTED_REVERSIBLE_CLIENT_LOAD_CHANNEL",
  "summary": "C0 read-only checks only. Active build confirmed 7.3.5.26972. Shipped client DB2 ranges show classes 1-12 occupied and class 13 empty; specialization 9013, skill line 14913 and spell 269713 are above shipped DB2 max IDs and therefore empty as shipped data, not proven loadable as new records. PowerType/Energy 3 occupied. Race 7 occupied by existing Gnome; create-list visual not tested. No client files changed and no runtime UI/spell tests run."
}```
<!-- CLIENT:END -->

## SERVER · 总协调填写

- S0：CP06 已固定。已完成原生职业边界、属性、建角、加载、世界准入及持久化相关 C++ 目标的 Linux 离线编译，尚未完成整核联编；正在接入技能门；未启动。账号角色、正常 1–12 职业、宠物专精须独立回归。
- 服务器可从数据库增加服务端记录（DB2DatabaseLoader），并不代表客户端能接收。WorldSession 登录初始化先发送含 class_expansion_requirement 的认证成功信息，之后才公告可用热修；HotfixHandler 只能在收到请求后序列化相应记录。**没有实证能使 26972 在原生建角前认识新职业及其 UI。** 不将公告成功视作加载成功。
- 验收项分开记录：服务端 DB2/所需 ID 与世界库门槛 → 认证候选 → 客户端建角前加载 → 侏儒原生可选/创建/选角 → 登录 → 技能书与拖栏 → 原生施放及日志 → 能量与 GCD → 重登与既有职业。当前均未跑实机。

## DECISION · 总协调填写

**C0 BLOCKED / C1 HOLD（不是永久 NO_GO）。** 依据 CLIENT 的 523988f8e4f1ff210d265865ee1287244b93fd62，随包静态数据未占用四个候选 ID；不覆盖服务端热修、正式运行时的 ID 冲突或 UI 功能。种族和 Energy 复用，按钮上限未证。**回退条件已由用户自备备份和独立测试副本满足，不要求一键回滚或逐步撤销。** 仅余阻塞：未实证该 build 能经正常、受支持方式在建角前原生加载新增职业，不要求重复扫描、下载、改装或启动。客户端停在 C0，服务端只做默认锁闭、可复核的离线检查点，保留旧服，不导库、不开服、不跑额外 CI。

**重新开门条件：** 有可追溯的、面向该 build 且明确受支持的扩展资料或授权开发环境，能验证建角前新增职业记录、界面及技能数据被原生读取；再核双方最终有效数据与 ID。由总协调另行更新 DECISION 后才可进 C1。插件、覆写战士、复用旧技能 ID 均非该目标。
