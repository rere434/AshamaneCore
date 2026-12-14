<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# COA 野蛮人 · 7.3.5 服务端模块

这是给原生战士自愿启用的 PvE 模块。**一个身份、两个专精方向、三个主动动作和三个可选天赋。** 角色的原职业、怒气、法术书和装备规则不变；不占用恶魔猎手的职业号，也不会自动给其他战士加技能。

基线：[LegionEmulationProject/AshamaneCore · legion · 043301c](https://github.com/LegionEmulationProject/AshamaneCore/commit/043301cc2d9b53ec9f7e69146fef2948585a4583)。26972 是客户端联调目标，不是已经通过实机验收的版本。模块不包含客户端、地图、提取数据或基础数据库。

## 启用和停用

1. 使用上游构建依赖。重新运行 CMake 配置，保留静态脚本中的 Custom 模块，按上游流程构建。默认关闭。
2. 停服，备份独立测试环境的 **characters** 库。先检查同名表是否存在，确认无冲突后将 [001_characters.up.sql](sql/001_characters.up.sql) 手工应用到角色库，而不是 auth、world 或 hotfixes。它只创建独立表，不转换现有角色。
3. 在 `worldserver.conf` 的 `[worldserver]` 段加入 `Coa.Barbarian.Enable = 1` 并完整重启。启动时先查表结构；缺表、缺必要列或关键类型不符时不执行职业读写。不要在运行中改表。
4. 用自己的 60 级以上（含 60）战士输入 `.coa check`。检查角色表、1464 物理模板、原生职业和主手。首次加入前 Active 显示 NO 是正常的。若命令变成公开聊天，请停止输入并检查开关、脚本注册与普通角色的原有 help 权限。命令不接受控制台、他人 GUID、任意法术号或客户端传入的伤害值。
5. 单个角色用 `.coa leave` 停用。卸载模块时先停服备份、关闭配置，再撤回代码。如需撤表，手工执行 [001_characters.down.sql](sql/001_characters.down.sql)，将整表改名保留；存在同名备份时不要覆盖。恢复前确认原名空闲，执行下列 SQL，再启用模块。

```sql
RENAME TABLE coa_legion_barbarian_v1_backup TO coa_legion_barbarian;
```

## 操作

`.coa help` 显示命令，`.coa status` 显示专精、天赋和资源。加入、切专精、退天赋、停用均需脱战并能自由行动。每个专精分别保存一个选择，两边天赋不叠加。使用攻击动作前，先面向、选中并普通攻击同一个近战范围内的敌对怪物。

| 命令 | 效果 |
| --- | --- |
| `.coa join brutality` | 启用残暴。 |
| `.coa talent beheader` | 斩首者：本次斩杀取得该目标的击杀归属才回满能量。 |
| `.coa talent relentless` | 无情：祖先打击命中、暴击并结算出正伤害时返还 10 点能量；全额吸收或最终被判为零伤害不返能，替换斩首者。 |
| `.coa strike` | 两专精共用祖先打击，消耗 35 点；基值按 (291 + 0.4 × 攻强) × 主手基础间隔毫秒 ÷ 2700 取整，再进入物理伤害处理。 |
| `.coa decapitate` | 残暴专用。敌怪生命必须严格低于 35%。本切片使用 573228 阶：按军团宿主归一化主手伤害的 220% 取整，之后加本阶固定项 276（固定项另计主手总百分比修正）。基础消耗 45；命中再扣剩余能量的一半向下取整，每额外消耗 1 点提高 1% 伤害。满能量起手命中余 28，未中余 55。 |
| `.coa join ancestry` | 启用先祖。 |
| `.coa talent fill` | 酒杯：每在线两秒一层，封顶五层。 |
| `.coa horn` | 羊角狂怒，消耗全部酒杯，每层将 120 秒冷却减少 12 秒，满杯后冷却 60 秒。三秒状态内祖先打击的共享冷却从 1.5 秒变为 1.05 秒。 |
| `.coa talent clear` | 清当前天赋。退掉酒杯时同时清层数和未满两秒的积时。 |

能量上限 100，每在线 100 毫秒恢复 1 点，离线不送能量或酒杯。角色 GUID 和账号同时绑定，换专精、停用或重登都不能取消狂怒冷却。出手前先写入消耗并核对版本，未确认则不执行伤害。无情和斩首者返能在伤害后另存；若第二次写入无法确认，会暂停该角色的模块状态，请重新登录核对。战斗与数据库不是一个原子事务，异常停机时可能已扣能或未完成返还。转账号、重用 GUID、删号恢复与整库回档需一并核对绑定表。

## 适配边界

这是职业玩法的首段实现。用军团原生 1464 模板作物理判定、日志与 133 类共享冷却的桥，不替玩家自动施放猛击，不把自定义编号直接写入客户端。命中、减免、吸收、伤害与击杀回调使用服务器接口，不等于完整原生法术施放与全部触发链。等级门槛、能量恢复、主手归一化与攻强换算、单天赋位和狂怒下的打击冷却是本版适配。不要把 573228 与早期阶 804414 的固定项混用。主手基础数据、属性和结算仍由军团宿主提供，不保证与其他版本的总伤害相同。尚无第三专精、完整技能树、普攻延长狂怒、队友光环或原生职业创建界面。本模块不调整副本、机器人或单刷规则。

## 验证

从工程根目录运行。后两条构建命令只生成对象文件，并不链接完整服务器。

```sh
g++ -std=c++14 -Wall -Wextra -Werror -pedantic -Isrc/server/scripts/Custom contrib/coa_barbarian/tests/rules.cpp -o /tmp/coa-rules
/tmp/coa-rules
python3 contrib/coa_barbarian/tests/mysql_roundtrip.py --prefix /usr
cmake -G Ninja -S . -B build-coa -DCMAKE_BUILD_TYPE=Debug -DUSE_SCRIPTPCH=1 -DUSE_COREPCH=1 -DWITH_WARNINGS=0 -DTOOLS=0 -DSCRIPTS=static -DSERVERS=1
ninja -C build-coa -j1 src/server/scripts/CMakeFiles/scripts.dir/Custom/coa_barbarian.cpp.o src/server/scripts/CMakeFiles/scripts.dir/Custom/custom_script_loader.cpp.o
```

- 规则测试覆盖生命阈值、命中与未中、冷却和资源边界。数据库测试面向 Debian 13 x86_64、MariaDB 11.8 嵌入式开发库、mariadb-install-db、C++17 和 Python 3。测试用临时空目录，取工程自带的角色表定义；不连接现有数据库。
- 适配测试编入实际 Custom 加载器和命令处理器，用替身提供玩家、时间、目标和战斗回调，SQL 由嵌入式 MariaDB 执行。覆盖缺表、错误列、账号隔离、重登读档、锁定期和写入失败。测试进程不是已登录的游戏客户端。
- 仍须在本地完成整服联编、授权 26972 同版数据导入与进服验收。先核普通战士和恶魔猎手不受影响；再实测命令输入、背身和视线、怪物真实扣血、战斗日志、共享冷却、重登与重启。副本入场、首领、掉落和钥石结算需另验。
