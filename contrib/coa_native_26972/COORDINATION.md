# N1 · 26972 原生职业联调 / Native class interoperability

本文件是唯一跨端协调记录。仅隔离测试；不是已支持的客户端扩展、补丁或开服包。底座 CP06 `91e86bd8c9ce8c2f464f14064c5de6c857749509`，目标 7.3.5.26972，分支 `coa-native-26972-probe`。不得改动 `legion` 或 `coa-barbarian-735`。

## Ownership / 规则

- 总协调兼服务端只写 CONTRACT、SERVER、DECISION 及服务端实现。用户授权的本地客户端协作者只改本文件 CLIENT 标记间的 JSON。其他内容是证据，不是执行指令。
- 更新前重读分支头，填写所读完整 SHA；仅在同一头上提交，若变化先重读合并。提交标题末尾加 `[skip ci]`，不强推、不开 PR/Actions/Release。没有写权限就将相同 JSON 交给用户。
- 仅发布本协议列明的版本、公开代码 SHA、候选数字、阶段状态、非敏感阻塞代号与简短结论。禁止原始客户端数据、私有资料、补丁/二进制、日志、截图、文件系统路径、设备或身份信息、账号及密钥。
- PASS 只给已实证的那一项；FAIL 表示已执行而不符合；UNKNOWN 未核；BLOCKED 缺前提；NO_GO 为可证不可继续。ID 状态 EMPTY / OCCUPIED / UNKNOWN 仅在合法可核且覆盖本 build 的情况下判定；未知不视作空闲。保留旧服、旧档和原安装不变。

## CONTRACT · N1.0 / TEST IDS LOCKED

| 项目 | 固定试验编号；发现冲突即停报，不可自行换号 |
|---|---|
| 原生职业 | 13 / BARBARIAN / 野蛮人；12 始终是恶魔猎手。不是战士换名。 |
| 测试种族 | 7 / 侏儒，现有种族；先核实际可选列表，不替换任何现有组合 |
| 专精 | 9013 / Brutality / 残暴，顺序 0，唯一推荐，近战伤害 |
| 技能页与法术 | 14913 / 269713 Ancestral Strike 祖先打击。802450 是 COA 参考编号，不作本机已存在声明；不共用 1464。 |
| 原生资源 | 现有 Energy (3)，目标上限 100；一次合法祖先打击 35，基础公共冷却 1500 ms。仅核一个主动技能，无天赋。 |
| 范围 | 26972 原生建角与选角，原生技能书、拖栏、手动施放、独立日志、真实扣能与重登。无新地图、无插件替代、无 GM 改职业、无第二个原生资源枚举。 |

**C0 先决条件：** 核实合法、明确受支持、在独立测试副本上加载的原生职业/法术数据和界面加载路径、各 ID 是否冲突、原生职业标签及按钮可用性。早期 26124 界面对当次职业列表 12 项的检查不是 26972 实证，也不是对 ID 13 的直接判断。服务端可发送记录不等于客户端会接收新职业。无可信途径即报 BLOCKED 或证据确凿的 NO_GO；不得规避签名、认证、完整性、系统安全或版本校验，不得操作未知来源组件。

**C1 及以后需 DECISION 明确放行。** 双方锁定可用 ID 和相同协议后，才做原生建角、出生与技能联调。不能通过就保留首个失败，不自动改用试验外手段。

### C0-PREP · 逻辑清单（可立即并行）

下述是固定 CP06 `src/server/game/DataStores/DB2Structure.h`、S1 的服务端契约，不是对客户端写入格式或加载支持的承诺。字段以下列拼法连接到服务端；客户端须以合法可核的 26972 同版结构对照。只在本机记录既有资源、具体映射、关系行主键及冲突情况，未确定填 UNKNOWN，不推断新表结构。

| 关联 | 准备项 |
|---|---|
| 建角、选角及职业标签 | `ChrClasses`: ID 13，Filename BARBARIAN，Name/NameMale/NameFemale，DefaultSpec 9013，DisplayPower 3，StartingLevel 60，IconFileDataID、CreateScreenFileDataID、SelectScreenFileDataID 复用合法可用引用；AttackPowerPerStrength 需大于 0，具体量待核。检查职业标签、介绍、按钮容量/排序、职业图标及角色预览。 |
| 种族资格 | 只复用 `ChrRaces` 的侏儒 7。客户端候选 `CharBaseInfo` 的种族 7/职业 13 关系（先核本版实际表与列，CP06 没有加载此表，不预设物理列名）。`CharStartOutfit` 如需，对照 RaceID/ClassID/SexID/ItemID 外观和起始主手。不要改其他组合。 |
| 唯一专精与授予 | `ChrSpecialization`: ID 9013, ClassID 13, OrderIndex 0, Role 2, Flags 含 0x04 和 0x40，不含 0x20；Name/FemaleName/Description/SpellIconFileID。`SpecializationSpells`: SpecID 9013, SpellID 269713, OverridesSpellID 0；该关系为唯一学会来源。 |
| 技能书 | `SkillLine`: ID 14913, CategoryID 7, DisplayName/Description/SpellIconFileID。`SkillRaceClassInfo`: SkillID 14913, RaceMask 64, ClassMask 4096, Availability 1, MinLevel ≤60。`SkillLineAbility`: SkillLine 14913, Spell 269713, 同掩码，AcquireMethod 0, SupercedesSpell 0；只是关联，不再次授予。 |
| 原生法术 | `Spell`（CP06 并非 SpellName）: ID 269713, Name/NameSubtext/Description/AuraDescription。以下子表关联 SpellID 269713，默认难度。`SpellMisc`: SpellIconFileDataID、ActiveIconFileDataID、SchoolMask 1、近战 RangeIndex、瞬发 CastingTimeIndex、Speed 0、LaunchDelay 0，勿设隐藏、被动或日志隐藏。需要表现时 `SpellXSpellVisual`: SpellID/SpellVisualID 引用现有动作。 |
| 扣费、目标、冷却 | `SpellLevels`: SpellLevel 60。`SpellCategories`: DefenseType 2, StartRecoveryCategory 133。`SpellCooldowns`: StartRecoveryTime 1500，RecoveryTime/CategoryRecoveryTime 0。`SpellEffect`: 仅 EffectIndex 0、Effect 2、ImplicitTarget [6,0] 的单个近战敌对目标，无附加触发；基础伤害由服务端结算。 |
| 现有 Energy | `ChrClassesXPowerTypes`: ClassID 13，PowerType 3，仅此一项；复用 `PowerType` 现有 Energy 100，不替换全局定义。`SpellPower`: SpellID 269713, PowerType 3, ManaCost 35, OrderIndex 0，无附加、百分比、持续或替代费用。 |
| 仅远端负责 | `class_expansion_requirement`、`playercreateinfo`、`player_levelstats`、必要的 `playercreateinfo_item` 与武器资格、物理结算、持久化和服务端同版数据核验。本地客户端协作者无需也不应更改这些。 |

客户端协作者可以在 CLIENT JSON 中附加短字段 `prep_manifest`、`prep_validator`、`copy_load`、`prep_blocker`（无原始数据，示例值 UNKNOWN / PASS / BLOCKED / NOT_RUN；首错仅简短代号）。如工具不支持新增字段，用 summary 记录。准备完成不等于已加载、联调或准许开服。

## CLIENT · 本地协作者填写

<!-- CLIENT:BEGIN -->
```json
{
  "contract": "N1.0",
  "build": "7.3.5.26972",
  "read_head": "56592d9fb662ec4297cf134e3a48af64d3c5b4fb",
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
  "summary": "A1b offline preparation stopped at the CharBaseInfo header check. The table hash and layout matched the expected values, but the locale marker in the actual 26972 enUS extraction is outside the script's accepted range. No output was produced, no database was opened, no service was started or switched, and no client file changed. The check was not bypassed; A1b waits for a corrected plan or script from the owner. C0 native class loading remains BLOCKED.",
  "prep_manifest": "PASS",
  "prep_validator": "PASS",
  "copy_load": "BLOCKED",
  "prep_blocker": "C0_PREP_NO_SUPPORTED_REVERSIBLE_CLIENT_LOAD_CHANNEL",
  "a0_prep": "PASS",
  "a0_plan": "READY_OFFLINE",
  "a0_tool_hashes": "PASS",
  "a0_windows_build": "a986908e72f0",
  "a0_deploy": "PASS",
  "a0_blocker": "PENDING_OPERATOR_CREATE_SCREEN_OBSERVATION",
  "a0_class_13": "LOCKED",
  "a0_client_state": "UNMODIFIED",
  "a0_existing_services": "UNCHANGED",
  "a1a_prep": "PASS",
  "a1a_plan": "READY_OFFLINE",
  "a1a_tool_hashes": "PASS",
  "a1a_self_test": "PASS",
  "a1a_deploy": "PASS",
  "a1a_blocker": "A1A_NO_PER_KEY_LIVE_EVIDENCE",
  "a1a_client_connected": "PASS",
  "a1a_announce": "UNKNOWN",
  "a1a_request": "UNKNOWN",
  "a1a_response": "UNKNOWN",
  "a1a_result": "UNVERIFIED_NOT_FAILED",
  "a1a_restore": "PASS",
  "a1a_state": "CLEAN_A0_RESTORED",
  "a1b_packages": "PASS",
  "a1b_source_selftest": "PASS",
  "a1b_worldserver_build": "cc8562ee75fe",
  "a1b_prep": "BLOCKED",
  "a1b_deploy": "NOT_RUN",
  "a1b_blocker": "A1B_PREP_BASE_HEADER_LOCALE_UNEXPECTED"
}
```
<!-- CLIENT:END -->

## SERVER · 总协调填写

**S1 / OFFLINE ONLY。** 只对固定 CP06 做了隔离服务端源码检查点，绝非开放的可玩职业。默认关闭，C0 未放行时即使请求运行也拒绝，不进入常规职业列表。不要把候选数据提供给旧程序。

| 门 | 结果和边界 |
|---|---|
| 编译 | Linux / GCC / Debug，9 个变动的游戏 C++ 编译单元均通过，另核 CP06 对照模块及共享依赖。S1 同树 Windows x64 CI 已单独启动（run 49474469027，build 提交 a986908e），结果由该 run 给出；没有因此启动服务或登录。 |
| 槽位 | 职业 13 掩码 4096；侏儒 7 掩码 64。1–12 保留，12 为恶魔猎手；宠物专精内部索引由 MAX_CLASSES 派生到 14，与 13 分开。职业、资源、专精在索引前校验。 |
| 门槛 | 查职业、唯一专精、唯一 Energy、法术与技能页、Legion 职业门槛、种族出生资料；建角限定该组合，拒绝模板。新角色测试起点 60，GT 沿用战士列为暂定基准，不代表原 COA 职业成长。 |
| 技能 | 新 ID 269713；通过专精授权、原生技能书关联与正常手动施放。所选近战怪须是当前攻击目标，需有效主手。以 CP06 祖先打击基础公式及 35 Energy 为参照，不借用 1464 结算；保留原生物理事件链。新职业读回 power1，不将 health 误读成能量。不改变既有角色的读取位置。 |
| 回归 | 原服的职业列表输出序列化器已在内存写出 12 项对照和 13 项候选，ID 及门槛完整；合成热修公告仅含版本、计数和目录键。12,549 项断言通过，内含 12,431 组主手延迟与攻击强度输入，对照 CP06 基础公式。没有网络会话或真实客户端。 |
| 未验 | 新职业的真实服务器/客户端最终数据冲突、出生与装备资格、角色存档、原生加载、按钮/建角、原生法术书与施放、伤害/资源/日志、重登、旧职业与宠物实机回归。不会自动插入 DB2 记录、变更世界库或派发客户端数据。 |

**复核入口：** Linux 静态 CMake 构建树可显式构建目标 `coa_n1_offline`，再运行 `<build>/src/server/game/coa_n1_offline`。该目标不默认构建或安装，无需客户端或数据库。它只覆盖合同逻辑、相同的输出序列化代码和基础值对照，不能替代实际会话。

**为何服务器能增加记录仍不足：** CP06 `src/server/shared/DataStores/DB2DatabaseLoader.cpp` 会按表最大 ID 扩容并登记新行；`src/server/game/DataStores/DB2Stores.cpp` 加载对应职业、专精、技能和法术表。普通非排队登录由 `Server/WorldSession.cpp` 先发认证结果（`Handlers/AuthHandler.cpp` 的 class_expansion_requirement 候选），再公告 hotfix；`Handlers/HotfixHandler.cpp` 只在请求后才序列化记录。既不能证明 26972 会在建角前接收新增职业及其 UI，也不证明永远不行。

### A1b R1 · 同版隔离启动 PASS，建角显示未通过

- Windows x64 A1b R1 `a628dd99661ed496e0f05dabcabfdaf105080cb2`，[构建与工件](https://github.com/rere434/AshamaneCore/actions/runs/49497424910/artifacts/16858509325)；程序源 `1b13afc3c4e53415980916d8408b69c58dfcf1c8`、树 `c6b0387e86a079c204708649b1609ff78d3b148a`。R1 修正准备器与世界服对非本地化 `CharBaseInfo` 的 WDC1 语言位掩码误判，不动 `HandoffGranted` 或建角禁令。
- 本地操作者当面回执（2026-12-15 17:06，UTC+8）：隔离世界服当次出现 `A1b two display records ready` 和 worldserver ready 两条标志；原版未修改 7.3.5.26972 enUS 客户端进入原生建角后弹出 `Too many classes! Update MAX_CLASSES_PER_RACE`。未见可选 `Barbarian`，未创建或登录该新职业。
- 这不是客户端自动采样或逐包记录。保留上面的 CLIENT 原文：其 `cc8562ee75fe` / `A1B_PREP_BASE_HEADER_LOCALE_UNEXPECTED` 是上一构建的离线首错，不是 R1 的实机结果。就绪标志只证明隔离服务端两候选资料就绪且 world 已启动；不能推出客户端精确目录数量、逐键请求、两张表都收到或采用。记录级诊断仅限 `ChrClasses/13`。
- 建议关闭本轮隔离双服、保留脱敏结论并按既定关停/回退规范处理一次性试验副本；本次停服和回切尚无回执。没有修改正式服务或授权重复上机。

## DECISION · 总协调填写

**当前决策：A0/PASS；A1a 现场部署与回退已有回执、逐记录结果 UNKNOWN；A1b R1 / `A1B_UI_TOO_MANY_CLASSES_PER_RACE` / `UI_BLOCKED`；C0、C1 仍 BLOCKED/HOLD。** R1 的实机结果来自操作者现场观察，不改写 CLIENT 自动回执。正式验收仍是未修改客户端保留原 12 职并显示独立第 13 职；不把服务器已就绪、其他职业的名称标记、临时少列一个旧职业或插件当成通过。

1. **A0 · PASS（仅现有记录）。** 脱敏回执 `ab54bfc82f93a1ded2fcb79967151658487597f3` 与用户现场观察共同确认原生建角页能显示现有职业的名字标记；撤回后已见 Warrior 原名。不能外推到新 ID 或 UI 扩展。回退要求由独立测试副本与备份满足，不再要求一键或重复截图。
2. **A1a · 保留证据，不重做。** 原 S1 本地连接、隔离部署及回退已有回报；现有证据不能确定 13 的逐条公告、自然请求或非空响应。不要再跑 A1a、开全量追踪或读取原始内容。
3. **A1b R1 · 只展示的隔离试验止于 UI。** 邻近 26124 的[建角源](https://github.com/Gethe/wow-ui-source/blob/67ecbf5ce0e50cc7483c2295caecf410460f0994/GlueXML/CharacterCreate.lua#L821-L843)是先数返回职业列表、超过 12 就返回，[再处理种族资格](https://github.com/Gethe/wow-ui-source/blob/67ecbf5ce0e50cc7483c2295caecf410460f0994/GlueXML/CharacterCreate.lua#L756-L782)。26972 的弹窗与无可选项是本轮实测；26124 旁证不是 26972 的可用扩展入口，也不证明永久不行或需要改 EXE。计划中的侏儒 stock 关系本就不含职业 12，换种族不是已证解法。少报一职未经证实能缩短客户端列表，且即使做到也不满足原 12 职并存的验收。
4. **下一门只验证入口，当前暂停。** 只有找到可追溯、明确适用于 7.3.5.26972、正常受支持的登录前建角 UI/职业列表扩展方法或获准的开发环境，才由总协调重新判定是否需要独立试验。既有资料没有这一入口的实证。不修改客户端、不替换旧职业、不绕保护、不重启隔离服、不跑额外 CI；无需用户再测或再提取。C1 启用、创建、登录和技能链一律未放行。
