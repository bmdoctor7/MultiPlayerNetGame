# MultiPlayerNetGame（Blaster）GAS + UnLua 重构与架构升级计划书

> **文档定位**：基于 `MultiPlayerNetGame`（UE 5.9，`master` 分支 `c30bfd3`）全量 C++ 源码、UE 5.9 引擎配置与蓝图资产审计制定的渐进式重构与升级终稿方案，明确 **GAS 重构范围、UnLua 接入范围、直接保留模块、高价值迭代升级项**、UE 5.9 引擎配置清单及分阶段落地路线。
>
> **参考工程**：`StudyDemo`（UE 5.9 已跑通 `Plugins/UnLua` + 极简 3 控件 CommonUI + GAS FFA 原型 + Automation Tests），本文标注了可直接复用其模式的部分、面向多人联机场景的修正与扩展设计，以及需规避的 UE 5.9 工程坑点。

---

## 一、当前项目基线审计（源码实查）

### 1.1 已有基础与已完成进度
- **引擎与网络层**：已升级至 **UE 5.9**，已启用 `GameplayAbilities`、`OnlineSubsystemSteam`、`SteamSockets`、`Cascade`（旧粒子兼容）及自研联机插件 `Plugins/MultiPlayerSession`。
- **GAS Phase 1（S1 骨架）已落地**：
  - `AbilitySystem/` 已包含：`UBlasterAbilitySystemComponent`（挂载于 `ABlasterPlayerState`，`Mixed` 复制模式，网络更新频率提升至 `100Hz/33Hz`）、`UBlasterAttributeSet`（`Health/MaxHealth/Shield/MaxShield` + `IncomingDamage` Meta-Attribute 及护盾优先吸收算法）、`UBlasterAssetManager`（已配置 `InitGlobalData()`）、`BlasterGameplayTags`（4 个 Native Tag）、`UBlasterAbilitySystemLibrary::ApplyBlasterDamage`（结构体 `FBlasterDamageRequest` 已预留 `ShotId` 字段）、`UGE_BlasterDamage`、`Content/Blueprints/AbilitySystem/Effects/GE_VitalInit.uasset`。
  - `ABlasterCharacter` 已实现 `IAbilitySystemInterface`、`PossessedBy`/`OnRep_PlayerState` 初始化及 `EndPlay` 中的 `ClearAvatarActorInfoIfMatching` 防护；`ABlasterPlayerController` 已通过 `BindToAbilitySystem` 监听血盾变化。
  - **现状缺口**：
    1. 目前仅 `AHitScanWeapon` 直连了 `ApplyBlasterDamage`，且存在**双重爆头倍率隐患**（`HitScanWeapon.cpp:36-47` 已把预乘后的 `HeadShotDamage` 塞入 `BaseDamage`，同时又附带 `bIsHeadShot = true` 写入 `Damage.Hit.HeadShot` Tag）；
    2. `AShotgun`、`AProjectileBullet`、`ULagCompensationComponent` 仍走旧 `UGameplayStatics::ApplyDamage`；
    3. `AProjectile::ExplodeDamage()`（`Projectile.cpp:94-129`，核心调用在 `L117-129`）仍使用 `UGameplayStatics::ApplyRadialDamageWithFalloff` 经 `OnTakeAnyDamage -> ReceiveDamage` 转发，导致爆头/爆炸 Tag、`HitResult` 与武器上下文丢失。**Phase 1 必须先重写 `ExplodeDamage()` 并统一所有伤害出口后，才能移除 `ABlasterCharacter::ReceiveDamage`。**

### 1.2 实查发现的现存 Bug 与架构隐患（B-01 ~ B-26，重构前/中必须根治）

| 编号 | 所在文件 / 精确位置 | 问题描述（源码实证） | 影响等级 |
| --- | --- | --- | --- |
| **B-01** | `Source/Blaster/PlayerState/BlasterPlayerState.cpp` (L53) | `//DOREPLIFETIME(ABlasterPlayerState, Team);` 被注释，队伍属性不会同步至客户端 | **高**（团队染色/客户端敌我判断失效） |
| **B-02** | `Source/Blaster/BlasterComponents/LagCompensationComponent.cpp` (L472-L497，具体 L478/L482/L487/L494) | `ShotgunServerScoreRequest_Implementation` 误取受害者 `HitCharacter->GetEquippedWeapon()` 计算伤害并作为 `DamageCauser`，而非攻击者 `Character->GetEquippedWeapon()` | **高**（霰弹枪 SSR 伤害错乱或为 0） |
| **B-03** | `Source/Blaster/BlasterComponents/LagCompensationComponent.cpp` (L69, L84-L85, L130-L169, L190, L261-L319, L379, L394, L524-L526) | ① `GetFrameToCheck` 在历史为空或 `OldestHistoryTime > HitTime` 时返回空 `FFramePackage`（L379/L394），`MoveBoxes` 直接 `Package.HitBoxInfo[Key]` 触发 `TMap` 断言崩溃（L524-L526）；② `InterpBetweenFrames` 缺 `Distance == 0` 除零保护（L69），且用 `VInterpTo/RInterpTo(..., 1.f, InterpFraction)` 在 `InterpFraction == 0` 时直接跳到 `YoungerFrame`（L84-L85）；③ `ConfirmHit/ShotgunConfirmHit` 仅测 `ECC_HitBox` 缺墙体遮挡检测；④ `ProjectileConfirmHit`（L190）未判空 `HitCharacter`/`HeadBox` | **极高**（服务端崩溃 + 穿墙判定风险） |
| **B-04** | `Source/Blaster/BlasterComponents/CombatComponent.cpp` (L50, L107, L269, L413/L423, L767-L773) | ① `77ed7e8` 回滚了朝天空射击修复，未命中时 `HitTarget=(0,0,0)`（L50/L269）；② `SetHUDCrosshairs` 残留红字 `AddOnScreenDebugMessage`（L107）；③ `OnRep_SecondaryWeapon` 误播主武器音效 `PlayEquipWeaponSound(EquippedWeapon)`（L773）；④ `ServerFire_Validate` 仅比对 `FireDelay` 浮点相等，服务端无真实射速频控（L413/L423） | **中-高**（弹道异常 + 反作弊缺口） |
| **B-05** | `Source/Blaster/GameMode/CaptureTheFlagGameMode.cpp` (L15) | `FlagCaptured` 计算了 `bool bValidCapture` 但未写 `if (!bValidCapture) return;` 守卫 | **中**（乌龙球边界隐患） |
| **B-06** | `Source/Blaster/BlasterComponents/BuffComponent.cpp` & `CombatComponent.cpp` (L211/L225) | `BuffComponent` 靠 `Tick + FTimerHandle + NetMulticast` 硬改 `MaxWalkSpeed`，与 `CombatComponent::SetAiming` 直接覆写 `MaxWalkSpeed` 互相覆盖；且 Late-Join 玩家丢失 Buff 状态 | **高**（经典状态冲突） |
| **B-07** | `Source/Blaster/HUD/BlasterHUD.cpp` (L82-L88) & `BlasterPlayerController.cpp` (L187-L227) & `BlasterCharacter.cpp` (L466) | `ElimMessages` 销毁控件后未从数组移除导致泄漏；`PlayerController` 堆砌 7 组 `bInitialize*` 与 `PollInit` 轮询，`Character` 也有独立 `PollInit`；`UReturnToMainMenu` 与 `UMenu` 手动切换 `InputMode`/光标 | **中**（UI 强耦合 + 内存泄漏） |
| **B-08** | `Source/Blaster/Weapon/ProjectileWeapon.cpp` (L41-L77) & `Projectile.cpp` (L15) & 武器蓝图 (`BP_AssaultRifle` / `BP_RocketLauncher` / `BP_Grenade`) | **【根因纠错】**客户端本地生成的非复制 SSR 投射物拥有 `ROLE_Authority`（`HasAuthority() == true`），因此 `AProjectile::BeginPlay` 实际**会**绑定 `OnComponentHit`。真实缺陷是：① `ProjectileWeapon.cpp:41-77` 所有 `World->SpawnActor<AProjectile>` 均**未判空**即解引用 `SpawnedProjectile->...`；② 武器蓝图 `BP_AssaultRifle`、`BP_RocketLauncher`、`BP_Grenade` 均未配置 `ServerSideRewindProjectileClass`，开启 SSR 即空指针崩溃或失效；③ `AProjectile` 构造默认 `bReplicates = true`（L15），非复制 SSR 投射物子类/蓝图必须显式设 `bReplicates = false` | **极高**（开启投射物 SSR 直接崩溃/失效） |
| **B-09** | `Source/Blaster/AbilitySystem/BlasterAbilitySystemComponent.cpp` (L8) | 构造函数显式设置 `PrimaryComponentTick.bCanEverTick = false;`，将阻断 `UAbilitySystemComponent`/`UGameplayTasksComponent` 的组件 Tick，进入 Phase 1 使用带 Tick 的 `UAbilityTask`/`UGameplayTask` 时会静默失效 | **高**（GAS 技能系统地雷） |
| **B-10** | `Source/Blaster/Character/BlasterCharacter.cpp` (L350, L439) | 死亡时通过 `ASC->AddLooseGameplayTag(BlasterGameplayTags::State_Dead)` 仅在服务端本地加 Tag，**不会同步给客户端与 Replay**；应改为复制型 `GE_State_Dead` | **中-高**（客户端/回放状态失真） |
| **B-11** | `Source/Blaster/GameMode/TeamsGameMode.cpp` (L39, L101-L118) | `Logout` 遗漏 `Super::Logout(Exiting)`；`PlayerEliminated` 计分未校验 `AttackerPlayerState != VictimPlayerState`，导致火箭/手雷自杀反而给己方队伍加分 | **中**（团队模式规则漏洞） |
| **B-12** | `Source/Blaster/PlayerController/BlasterPlayerController.cpp` (L605, L792) & `BlasterCharacter.cpp` (L774) | ① `HandleCooldown` 未判空 `BlasterHUD->CharacterOverlay` 直接 `RemoveFromParent()`（L792），Cooldown 期间中途加入会空指针崩溃；② `CheckPing` 拿已是真实毫秒的 `PlayerState->ExactPing` 与 `HighPingThreshold=50.f` 比较（残留旧版 `ping / 4` 注释，L605），正常 50ms 延迟即误触发高 Ping 警告并关闭 SSR；③ `GrenadeButtonPressed` 漏写 `if (bDisableGameplay) return;`（L774） | **高**（崩溃 + SSR 误关 + 结算期可投雷） |
| **B-13** | `Source/Blaster/Weapon/Weapon.cpp` (L115, L143, L170, L374) | `OnEquipped` 用 `!HighPingDelegate.IsBound()` 判重（检查全局任意绑定而非 `IsAlreadyBound(this, ...)`），且 `OnPingTooHigh` 直接覆写武器实例的 `bUseServerSideRewind`，武器掉落被低延迟玩家拾取后状态污染 | **中**（多人 SSR 开关串扰） |
| **B-14** | `Source/Blaster/GameMode/BlasterGameMode.cpp` (L144-L158) | `RequestRespawn` 未检查 `PlayerStarts.Num() > 0` 直接索引 `PlayerStarts[Selection]`（L155-L156，空数组越界崩溃），且团队模式未在 `ChoosePlayerStart` 按队伍选点，依赖 `Character::PollInit -> SetSpawnPoint` 二次瞬移造成出生闪现 | **中-高**（潜在崩溃 + 出生瞬移） |
| **B-15** | `Source/Blaster/GameState/BlasterGameState.cpp` (L35-L68) & `BlasterGameMode.cpp` (L160-L173) | `RedTeamScores/BlueTeamScores/OnRep_*` 硬假设 `GetFirstPlayerController()` 必为 `ABlasterPlayerController`（Dedicated Server 与 Replay 回放控制器下失效）；`PlayerLeftGame` 将离局玩家移出 `TopScoringPlayers` 后未重选新领跑者与同步皇冠 | **中**（回放/DS 失效 + 皇冠失联） |
| **B-16** | `Source/Blaster/CaptureTheFlag/FlagZone.cpp` (L21-L74) | `BeginPlay` 双端绑定重叠且 `OnSphereOverlap` 缺 `HasAuthority()` 守卫，客户端提前本地 `HeldFlag->ResetFlag()` 造成状态拉扯；掉落旗帜回退路径（L59-L70）未校验有效搬运状态 | **中**（CTF 双端状态不同步） |
| **B-17** | `Source/Blaster/PlayerController/BlasterPlayerController.cpp` (L509-L545) | `SetHUDTime` 在 Host 端计算 `GetCountdownTime() + LevelStartingTime`（L529）重复叠加了一次 `LevelStartingTime`；且 `uint32 SecondsLeft = FMath::CeilToInt(TimeLeft)`（L515）在 `TimeLeft < 0` 时无符号下溢回绕为 `4294967295` | **中**（Host 倒计时偏移 + 下溢） |
| **B-18** | `Source/Blaster/Character/BlasterCharacter.cpp` (L242-L247, L1245-L1253, L1298-L1315) | 比赛非 `InProgress` 销毁角色时仅销毁 `EquippedWeapon` 漏掉 `SecondaryWeapon`（L242-L247）；`MulticastElim` 仅在 `bAiming` 为真时关狙击镜（L1245-L1253），异常状态易残留 UI；`DropOrDestroyWeapons` 丢旗后未清空 `Combat->TheFlag` 且未复位 `bHoldingTheFlag`（L1298-L1315） | **中**（武器泄漏 + 夺旗/开镜残留） |
| **B-19** | `Source/Blaster/Pickups/Pickup.cpp` (L62-L83) & `Ammo/Health/Shield/Speed/JumpPickup.cpp` | `APickup::Destroyed()` 无条件播拾取音效与粒子，关卡切换/重启时全图拾取点同时爆特效；所有子类 `OnSphereOverlap` 未排除 `IsElimmed()` 尸体，且 `Destroy()` 写在 `if (BlasterCharacter)` 块外导致非角色碰撞也会销毁拾取物 | **中**（切图爆音 + 尸体/杂物吞道具） |
| **B-20** | `Source/Blaster/HUD/ReturnToMainMenu.cpp` (L38-L49, L112-L121) & `OverheadWidget.cpp` (L93-L102) | `MenuSetup` 反复 `AddDynamic` 绑定 `MultiplayerOnDestroySessionComplete`（L46）存在重复绑定断言风险；玩家死亡重生读秒期间 `GetPawn()==nullptr`（L112）无法点击退局；`OverheadWidget::NativeDestruct` 内调用 `RemoveFromParent()`（L96）属于非法重入 | **中**（死亡无法退局 + 委托/UI 隐患） |
| **B-21** | `Source/Blaster/Weapon/Flag.cpp` (L23-L46) & `Source/Blaster/Weapon/Weapon.cpp` (L79-L95) | ① `AFlag::ResetFlag()` 清除了 `FlagBearer->SetHoldingTheFlag(false)`（L28）但**未清空 `Combat->TheFlag`**，持旗者后续阵亡时 `DropOrDestroyWeapons()` 会误调用 `TheFlag->Dropped()` 把已归位或已被他人持有的旗帜强行丢出；② `AWeapon::OnWeaponStateSet()`（L79-L95）缺少 `EWeaponState::EWS_Initial` 分支，旗帜归位后客户端不会重置网格碰撞/物理与高亮状态 | **高**（CTF 旗帜归位被二次劫持） |
| **B-22** | `Source/Blaster/BlasterComponents/CombatComponent.cpp` (L552-L572) | `ServerLaunchGrenade_Implementation` 缺少任何状态/弹药/禁用/频控校验（不验 `CombatState == ECS_ThrowingGrenade`、`Grenades` 扣减凭证或 `bDisableGameplay`），客户端可直刷该 Server RPC 无限生成手雷 | **高**（严重服务端反作弊漏洞） |
| **B-23** | `Source/Blaster/BlasterComponents/LagCompensationComponent.cpp` (L361-L370, L472-L498) | `ShotgunServerScoreRequest_Implementation` 未对客户端传入的 `HitCharacters` 数组去重（也未限制 `HitLocations.Num() <= NumberOfPellets`），恶意客户端重复传入同一目标指针 N 次即可触发 N 倍伤害，且重复 `MoveBoxes` 污染 `CurrentFrames` 恢复 | **高**（霰弹枪刷倍伤作弊 + 碰撞污染） |
| **B-24** | `Source/Blaster/BlasterComponents/CombatComponent.cpp` (L823-L839) | `FinishSwapAttachWeapons()` 交换主副武器后未对 `EquippedWeapon` / `SecondaryWeapon` 判空即直接解引用调用 `SetWeaponState`（L832/L837），切枪动画期间死亡丢枪或武器被销毁会导致服务端空指针崩溃 | **高**（服务端崩溃风险） |
| **B-25** | `Source/Blaster/Weapon/Weapon.cpp` (L46-L54, L317-L326) | ① `AWeapon::BeginPlay()` 未加 `HasAuthority()` 保护，客户端也启用 `AreaSphere` 重叠并与服务端 `COND_OwnerOnly` 复制状态打架；② `OnSphereEndOverlap`（L324）未校验 `OverlappingWeapon == this` 即无条件置空 `nullptr`，玩家同时踩中两把武器离开其中一把时会误清另一把的拾取提示 | **中**（拾取提示错乱 + 双端状态冲突） |
| **B-26** | `ProjectileGrenade.cpp` (L41-L45) / `Projectile.cpp` (L32-L35) / `Casing.cpp` (L8, L28-L32, L52) / `PickupSpawnPoint.cpp` (L7-L8, L10-L19) | ① `AProjectileGrenade::Destroyed()` 直接调用 `ExplodeDamage()`，切图/重启销毁 Actor 时原地误爆；② `AProjectile::BeginPlay()` 注释掉了 `IgnoreActorWhenMoving(GetOwner(), true)`，高速运动易自撞；③ `ACasing` 开启空 `Tick` 且仅在 `OnHit` 才 `SetLifeSpan(5.f)`，掉出地图永久泄漏；④ `APickupSpawnPoint` 开启空 `Tick`、无意义 `bReplicates = true` 且客户端也启动 `StartSpawnPickupTimer` | **中**（切图误爆 + 自撞 + 内存/网络浪费） |

> **配置层同步发现（详见三.D.4 节 UE 5.9 配置清单）**：`Config/DefaultEngine.ini:99-114` 存在 `USteamSocketsNetDriver` 未配置 `NetServerMaxTickRate=60`（其直接继承 `UNetDriver` 默认仅 **30Hz**，不继承 `IpNetDriver`）以及 `L101` `DriverClassNameFallback` 拼写错误；`Config/DefaultGame.ini:63` 开启了 `bCookMapsOnly=True` 且缺少 GAS/UI 的 `DirectoriesToAlwaysCook` 与 UnLua 的 `DirectoriesToAlwaysStageAsUFS`。

---

## 二、核心架构原则：C++ / GAS / UnLua 职责边界

重构最忌“为了用技术而用技术”（如把每帧射线写进 Lua，或把高频开火冷却做成每发同步的 GAS GE）。本项目严格遵守三层职责红线：

![MultiPlayerNetGame GAS + UnLua + CommonUI + SSR + Replay 目标架构蓝图](docs/refactor_architecture.png)

**三条硬性约束**：
1. **禁止在 Lua 中运行高频 `Tick`**：准星射线检测、FOV 插值、SSR 历史帧采样、动画更新、移动预测全部保留在 C++。
2. **禁止在 GAS 之外直接修改受控战斗属性**：删除 `Character::SetHealth/SetShield` 绕过 GE 的写路径；移动速度（含站立/蹲伏）与跳跃力全部通过 GAS `AttributeSet` 聚合后同步至 `CharacterMovementComponent`（并保证移动预测对齐）。
3. **禁止用零散 `NetMulticast` 或非复制 Loose Tag 替代状态同步**：持续状态（死亡 `State.Dead`、持旗 `State.Flag.Carrying`、领跑皇冠、Buff 特效）收口至复制型 GE / 持续型 `GameplayCue` / Replicated Attribute，确保 Late-Join 与 Replay 时间轴回拖（Scrub）幂等。

---

## 三、全项目模块改造分类清单

### 总览决策矩阵（覆盖 `Source/Blaster/` 与 `Plugins/` 全量模块）

| 现有模块 | 涉及主要类 / 文件 | 决策分类 | 重构 / 升级方向简述 |
| --- | --- | --- | --- |
| **GAS 基础设施** | `AbilitySystem/*`, `BlasterPlayerState` | **保留并深化（GAS）** | 修 B-09/B-10；补全 `MoveSpeed/CrouchSpeed/JumpZVelocity`、`MultiplyCompound`、`DamageExecCalc`、持续型 Cue、InputTag、`FastReplication=True` 与持久 ASC 死亡清理契约 |
| **Buff 与拾取物** | `BuffComponent`, `Pickups/*` | **GAS 完全重构** | 修 B-19/B-26；废弃 `BuffComponent`，全部改为 `GameplayEffect` + `GameplayCue`；数值由 `PickupConfig.lua` 驱动 |
| **战斗动作与状态机** | `CombatComponent` (901行), `BlasterTypes/CombatState.h` | **GAS 拆分重构 + C++ 瘦身** | 修 B-04/B-22/B-24；开火/瞄准/换弹/投雷/切枪拆为 5 个 GA，进入死/禁/持旗显式 `CancelAbilities`；`CombatComponent` 瘦身为装备/挂点/准星组件 |
| **武器与投射物** | `Weapon/*` (`Weapon`/`HitScan`/`Shotgun`/`Projectile*`) | **GAS 伤害统一 + 预测对齐 + UnLua 数值化** | 修 B-08/B-13/B-25/B-26；重写 `ExplodeDamage()`（球形重叠 + 墙体 LOS + 衰减）；统一传原始 `Damage` 防双倍爆头；参数迁入 `WeaponConfig.lua` |
| **角色输入、视角与淘汰** | `BlasterCharacter`, `Interfaces/InteractWithCrosshairsInterface` | **GAS 适配 + 保留视角/碰撞** | 战斗输入改 InputTag 路由；非 GA 输入（Move/Jump/Crouch/RotateInPlace）保留 Tag 守卫；迁出 `Character::PollInit` 4 项非 UI 职责；受击/淘汰/皇冠改 Cue；保留 FPS/TPS 与 18 HitBox |
| **延迟补偿（SSR）** | `LagCompensationComponent` | **保留 C++ + 重点重构升级** | 修 B-02/B-03/B-08/B-23；RingBuffer 零分配 + 墙体遮挡 + 同通道 `FGameplayAbilityTargetData`（`ClientShotId`/`FPredictionKey`）消解 1-RTT 悖论 + RTT 钳制 + 中位数滤波 |
| **HUD、铭牌与菜单** | `HUD/*` (`BlasterHUD`/`Overlay`/`Elim`/`ReturnToMainMenu`/`OverheadWidget`), `PlayerController` (UI部分), `BlasterTypes/Announcement.h` | **CommonUI + UnLua 重构** | 升级为 Lyra 4 层 CommonUI（狙击镜入 `UI.Layer.Game`）+ ViewModel 消灭 `PollInit`；播报/结算/菜单文案入 Lua；`OverheadWidget` 事件化；修 B-07/B-12/B-17/B-20 |
| **赛制与游戏模式** | `GameMode/*` (`Blaster`/`Teams`/`CTF`/`Lobby`), `GameState` | **C++ 框架保留 + UnLua 规则钩子** | 修 B-05/B-11/B-14/B-15；队伍出生点迁入 `ChoosePlayerStart`；`LobbyGameMode` 硬编码地图与赛制规则/加时/连杀迁入 `MatchConfig.lua` & Lua 钩子 |
| **动画蓝图与类型** | `BlasterAnimInstance`, `ABP_*`, `Montage/*`, `BlasterTypes/Team.h`, `TurningInPlace.h` | **保留（轻量适配）** | 仅将 `CombatState/bAiming` 读取源切换为 GAS Tag，保留完整 Locomotion/AimOffset/FABRIK 与 `ETeam`/`ETurningInPlace` |
| **联机会话插件** | `Plugins/MultiPlayerSession` | **保留底层 + UI 层解耦** | 保留 `UMultiPlayerSessionSubsystem`；修正 `SteamSocketsNetDriver` 60Hz 与 Fallback 配置；用 CommonUI + UnLua 替换旧 `UMenu` |
| **夺旗与场景组件** | `Flag`, `FlagZone`, `TeamPlayerStart`, `Casing`, `RocketMovementComponent`, `PickupSpawnPoint` | **保留 + Bug 根治 + Tag 联动** | 修 B-05/B-16/B-21/B-26；持旗挂载 `GE_HoldingFlag` (`State.Flag.Carrying`) 并显式取消活跃战斗 GA；修复 `Casing` 生命周期与 `PickupSpawnPoint` 服务端专属化 |
| **战局回放与测试** | 新增 `Replay/`, `Tests/` | **全新迭代升级** | 接入 UE Replay (`UDemoNetDriver` + 内置模块 `LocalFileNetworkReplayStreaming`) + Automation Tests + Unreal Insights/NetProfiler 量化调优 |

---

### A. 需要以 GAS 重构的模块（详细设计）

#### A.1 `BuffComponent` 与 `Pickups/`（完全退场旧组件）
- **现状问题**：`UBuffComponent` 每帧 `Tick` 手动算回血/回盾并直接调用 `Character->SetHealth/SetShield`；速度和跳跃 Buff 使用 `FTimerHandle + Multicast` 直接改写 `CharacterMovementComponent`，与瞄准减速互相覆盖，且无法处理同源/异源 Buff 叠加与 Late-Join。
- **GAS 重构方案（严格遵循 UE 5.9 公式、Stacking 规范与 `CMC` 预测对齐）**：
  1. **扩展 `UBlasterAttributeSet` 并精准匹配 UE 5.9 `EGameplayModOp` 公式**：
     - 新增 `MoveSpeed`（默认 600）、`CrouchSpeed`（默认 300）、`JumpZVelocity`（默认与角色蓝图一致）。
     - **【UE 5.9 公式纠错】**：实查 UE 5.9 `GameplayEffectTypes.h:117-134`，属性聚合公式为：
       ```text
       FinalValue = ((BaseValue + AddBase) * MultiplyAdditive / DivideAdditive * MultiplyCompound) + AddFinal
       ```
       其中 `MultiplyAdditive` 是**加性百分比偏移**（`1.0 + Σ(Mod - 1.0)`），**并非连乘**（例如两个 `0.65x` 的 `MultiplyAdditive` 会算成 `1 - 0.35 - 0.35 = 0.30`，三个甚至变成负数 `-0.05`！）。
     - **本项目 ModifierOp 选型规范**：
       - 加速 Buff（`GE_Buff_Speed`）：对 `MoveSpeed` / `CrouchSpeed` 使用 **`EGameplayModOp::AddBase`**（旧称 `Additive`，如 `+280`）；
       - 瞄准减速（`GE_AimSlow`）及未来各类比例减速/增速：统一使用 **`EGameplayModOp::MultiplyCompound`**（如 `×0.65`），确保多个比例修饰器严格按数学连乘叠加，永远不会算出负数或非线性失真（规避 `StudyDemo` 单倍率下使用 `MultiplyAdditive` 的潜在陷阱）。
     - **`JumpZVelocity` 属性同步**：在 `ABlasterCharacter` 初始化 ASC 后，注册 `ASC->GetGameplayAttributeValueChangeDelegate(UBlasterAttributeSet::GetJumpZVelocityAttribute())`，双端实时将聚合后的 `JumpZVelocity` 同步至 `GetCharacterMovement()->JumpZVelocity`（并在初始化时同步一次初值）。
  2. **`CharacterMovementComponent` 多人预测对齐（显式二选一方案）**：
     - **方案 A（推荐，工业级零回弹）**：新增轻量 `UBlasterCharacterMovementComponent` 覆写 `GetMaxSpeed()`（站立读取聚合后的 `MoveSpeed`，蹲伏读取 `CrouchSpeed`），并通过自定义 `FSavedMove_Character` 同步瞄准预测位（`FLAG_Custom_0`）打包进 `ServerMove`；加速 Buff 走 `MoveSpeed` 聚合、开镜减速走预测位与 `GE_AimSlow` 对齐，双端每帧 `GetMaxSpeed()` 确定性一致，彻底消灭 Rubber-banding。
     - **方案 B（轻量纯 GAS，零自定义 `FSavedMove`）**：不扩展 `FSavedMove_Character`，由 `GA_Aim`（`LocalPredicted`）通过 `FPredictionKey` 本地预测应用 `GE_AimSlow` 修改 `MoveSpeed`，`UBlasterCharacterMovementComponent::GetMaxSpeed()` 直接从 `ASC` 读取聚合后的 `MoveSpeed` / `CrouchSpeed`。实现更轻，但高丢包下开镜首帧可能出现极轻微服务端位置纠正（需在 `Net PktLag=150` 下实测确认体验）。
  3. **建立 UE 5.9 标准 GameplayEffect 族（含 Stacking 编译坑点规避）**：
     - 统一使用 `UTargetTagsGameplayEffectComponent` 授予 Tag（禁用已废弃的 `InheritableOwnedTagsContainer`）。
     - **【UE 5.9 C++ GE Stacking 坑点】**：UE 5.9 中 `UGameplayEffect::SetStackingType(...)` 位于 `#if WITH_EDITOR` 块内且缺少 `UE_API` 导出，在 Runtime C++ 调用会导致 Non-Editor/Shipping 编译失败与 `LNK2019`。**推荐优先将 GE 制作为蓝图 DataAsset**（`Content/Blueprints/AbilitySystem/Effects/GE_*`）；若确需在 C++ 构造函数中定义 GE（如 `StudyDemo/Source/StudyDemo/Private/GASBlaster/GASBlasterGameplayEffects.cpp`），应直接赋值 `StackingType = EGameplayEffectStackingType::AggregateByTarget;` 并用 `PRAGMA_DISABLE_DEPRECATION_WARNINGS` / `PRAGMA_ENABLE_DEPRECATION_WARNINGS` 包裹。
     - **GE 清单**：
       - `GE_Heal_HoT` / `GE_Shield_HoT`：`HasDuration` + `Period`（0.2s/跳，`SetByCaller` 注入单跳回复量），打上 `Effect.ClearOnDeath` 资产标签。
       - `GE_Buff_Speed`：`HasDuration` + `StackLimitCount=1` + `RefreshOnSuccessfulApplication`，对 `MoveSpeed` / `CrouchSpeed` 做 `AddBase`，授予 `State.Buff.Speed` 与 `GameplayCue.Buff.Speed`，打上 `Effect.ClearOnDeath`。
       - `GE_Buff_Jump`：同上，修改 `JumpZVelocity`（`AddBase`），授予 `State.Buff.Jump` 与 `GameplayCue.Buff.Jump`，打上 `Effect.ClearOnDeath`。
       - `GE_AimSlow`：`Infinite`（`GA_Aim` 激活施加、结束移除），对 `MoveSpeed` 做 **`MultiplyCompound`**（如 `0.65`）并授予 `State.Combat.Aiming`，打上 `Effect.ClearOnDeath`。
       - `GE_State_Dead`：`Infinite` 复制型 GE，授予 `State.Dead`，并挂载持续型 `AGameplayCueNotify_Actor`（`GameplayCue.Elim`），打上 `Effect.ClearOnDeath`（重生初始化时移除）。
       - `GE_HoldingFlag`：`Infinite` 复制型 GE，授予 `State.Flag.Carrying`，打上 `Effect.ClearOnDeath`。
       - `GE_LeadCrown` / `GE_State_Disabled`：`Infinite` 复制型 GE，分别授予 `State.Lead`（挂载 `GameplayCue.LeadCrown`）与 `State.Disabled`（热身/结算锁定）；**不打 `Effect.ClearOnDeath`**，跨死亡重生持久保留。
  4. **改造 `APickup` 子类（同步修复 B-19 / B-26）**：`Health/Shield/Speed/JumpPickup` 在服务端 `OnSphereOverlap` 严格校验 `ABlasterCharacter && !IsElimmed()` 后读取 `PickupConfig.lua` 构造 `FGameplayEffectSpecHandle` 并 `ApplyGameplayEffectSpecToTarget`，拾取成功才触发 `GameplayCue.Pickup.*` 并销毁自身（禁止在 `Destroyed()` 中无条件播特效）；`APickupSpawnPoint` 关闭空 `Tick` 与 `bReplicates`。迁移完成后彻底删除 `UBuffComponent`。

#### A.2 `CombatComponent` 动作拆分、持久 ASC 生命周期与输入守卫
- **现状问题**：`UCombatComponent` 承担 11 项职责（901 行），靠 `ECombatState` + `bLocallyReloading` + `bCanFire` 维护脆弱状态机；且 `ABlasterCharacter::PollInit()` 与非 GA 输入耦合了大量业务初始化与状态守卫。
- **GAS 重构方案**：
  1. **拆出 5 个核心 `UBlasterGameplayAbility`**（`InstancedPerActor`，战斗主流程 `LocalPredicted`，支持 InputTag 触发与可选 UnLua 轻量钩子）：
     - **`GA_Fire`**：
       - **射速控制红线**：**切勿为全自动高频武器（8~15 发/秒）每发创建/销毁复制型 GAS Cooldown GE**，以免造成 `ActiveGameplayEffects` FastArray 高频复制抖动。沿用 **Lyra / `StudyDemo`** 方案：在 `GA_Fire` 内使用本地循环计时器 + 服务端时间戳节流校验（`LastFireServerTime + FireDelay * 0.92f`），仅对长冷却技能（如 `GA_ThrowGrenade`）使用 GAS `HasDuration` Cooldown GE。
       - **弹药预测收敛**：废弃 `AWeapon` 旧 `Sequence` 补偿，统一由服务端在 `GA_Fire` 权威扣除 `Ammo` + 客户端本地表现预测，弹药为 0 时拒绝激活。
       - **统一伤害出口（含 `ExplodeDamage()` 必须重写）**：
         - `HitScan / Projectile / Shotgun` 全部直连 `UBlasterAbilitySystemLibrary::ApplyBlasterDamage`；
         - **【Phase 1 必做】重写 `AProjectile::ExplodeDamage()`（`Projectile.cpp:94-129`，原调用在 `L117-129`）**：废弃 `UGameplayStatics::ApplyRadialDamageWithFalloff`，改为服务端执行 **`OverlapMultiByChannel`（球形范围检索角色）+ `LineTraceSingleByChannel`（墙体/掩体 LOS 遮挡校验，推荐 `ECC_Visibility` 并忽略弹体自身与目标角色，或用 `LineTraceSingleByObjectType(ECC_WorldStatic)` 防止其他 `Pawn` 阻挡溅射视线）+ 径向距离衰减计算** -> 逐目标调用 `ApplyBlasterDamage`（携带 `Damage.Type.Explosive` Tag 与爆炸中心 `HitResult`）。仅在全部武器与爆炸完成直连后，再彻底移除 `ABlasterCharacter::ReceiveDamage` 兼容桥接。
     - **`GA_Aim`**：按住激活、松开结束；施加/移除 `GE_AimSlow`（`State.Combat.Aiming`）；触发本地 FOV 目标切换。**【UI 归属纠错】**：狙击镜覆盖层属于 HUD 表现，放在 **`UI.Layer.Game`（`UBlasterHUDLayout` 内部）** 由 `State.Combat.Aiming` Tag + 狙击枪武器类型事件驱动显隐，**绝不压入 `UI.Layer.GameMenu` 栈**（避免破坏游戏输入焦点与栈冲突）。
     - **`GA_Reload`**：施加 `GE_Reloading`（`State.Combat.Reloading`）；利用 `AbilityTask_PlayMontageAndWait` + `AbilityTask_WaitGameplayEvent` 接收 `Event.Montage.ReloadFinish` 与 `Event.Montage.ShotgunShell`。通过 `GA_Fire` 配置 `CancelAbilitiesWithTag(Ability.Combat.Reload.Interruptible)` 实现霰弹枪换弹打断。
     - **`GA_ThrowGrenade`**：配置 GAS `Cost`（扣除手雷数）与 GAS `Cooldown` GE（`Cooldown.Combat.Grenade`）；通过 `AbilityTask_WaitGameplayEvent(Event.Montage.LaunchGrenade)` 在服务端精准生成 `AProjectileGrenade`（彻底根治 B-22 客户端直刷 `ServerLaunchGrenade` 漏洞）。
     - **`GA_EquipOrSwapWeapon`**：拾取地面武器或主副武器切换，持 `State.Combat.Swapping` 阻塞开火与换弹，切枪时自动 `CancelAbilitiesWithTag(Ability.Combat.Reload)`，并对交换后的武器指针做完整判空（根治 B-24）。
  2. **持久 `PlayerState` ASC 的死亡/重生清理契约（关键！）**：
     - 因 ASC 挂载于跨命周期的 `ABlasterPlayerState`，必须建立严格生命周期契约：
       - **能力只授予一次**：在 `ABlasterPlayerState` 维护 `bool bStartupAbilitiesGiven = false;` 守卫，防止每次重生 `PossessedBy` 重复 `GiveAbility`；
       - **按 Tag 精准清理单命期 GE**：角色死亡/重生初始化时，服务端统一调用 `ASC->RemoveActiveEffectsWithAssetTags(FGameplayTagContainer(Effect_ClearOnDeath))`，一次性清除 `GE_Heal_HoT`、`GE_Shield_HoT`、`GE_Buff_Speed`、`GE_Buff_Jump`、`GE_AimSlow`、`GE_Reloading`、`GE_HoldingFlag` 以及旧命的 `GE_State_Dead`；
       - **保留跨命期状态 GE**：`GE_LeadCrown`（领跑皇冠）与 `GE_State_Disabled`（热身/结算期赛制锁定）不带 `Effect.ClearOnDeath`，重生后自动保持一致；
       - **安全解除旧 Avatar**：继续保留 `EndPlay` 中的 `ClearAvatarActorInfoIfMatching(this)` 防护。
  3. **显式 `CancelAbilities` 与非 GA 输入守卫**：
     - **【GAS 语义坑点】**：`ActivationBlockedTags` 仅阻止**新技能激活**，**不会**自动中止**已在运行中**的 GA（如正按住的 `GA_Fire`/`GA_Aim`、读条中的 `GA_Reload`/`GA_ThrowGrenade`/`GA_EquipOrSwapWeapon`）。因此进入 `State.Dead`、`State.Disabled` 或 `State.Flag.Carrying` 时，服务端必须显式调用 `ASC->CancelAbilities(&CombatAbilityTags)` 立刻打断全部活跃战斗技能。
     - **非 GA 输入守卫**：`Move`、`Jump`、`Crouch`、`RotateInPlace` 未全部 GA 化时，`ActivationBlockedTags` 无法拦截它们！必须在这些入口保留极简的 GAS Tag 守卫（例如 `Move`/`RotateInPlace` 检查 `State.Dead || State.Disabled`，`Jump`/`Crouch` 检查 `State.Dead || State.Disabled || State.Flag.Carrying`；或将跳跃进一步封装为 `GA_Jump`），彻底淘汰旧 `bDisableGameplay` / `bHoldingTheFlag` 布尔散点（同时保留结算期自由 `Look` 体验）。
  4. **删除 `ABlasterCharacter::PollInit()` 前必须迁出的 4 项非 UI 职责**：
     实查 `BlasterCharacter.cpp:466-532`，`Character::PollInit()` 承载了 4 项非 UI 关键业务，**严禁在未迁出前直接删除**：
     - ① `OnPlayerStateInitialized()`（`SetTeamColor` 及初始分数/死亡推送）-> 迁至 `PossessedBy` + `OnRep_PlayerState` + `ABlasterPlayerState::OnRep_Team` 事件回调；
     - ② `SetSpawnPoint()`（团队出生点重定位）-> 迁至服务端 `ATeamsGameMode::ChoosePlayerStart`（重写标准选点接口，根治 B-14 二次瞬移）；
     - ③ 领跑皇冠补发（`TopScoringPlayers.Contains` -> `MulticastGainedTheLead`）-> 由挂在持久 `PlayerState` ASC 上的 `GE_LeadCrown` + `GameplayCue.LeadCrown` 自动接管；
     - ④ `SpawnDefaultWeapon()`（服务端出生发默认武器）-> 迁至服务端 `PossessedBy`（或 `BeginPlay` 服务端权威路径，加防重标记）。
  5. **`UCombatComponent` 瘦身（可更名 `UBlasterEquipmentComponent`）**：仅保留：① 主/副武器与旗帜槽位及 `OnRep` 骨骼挂点（同步修 B-04 副武器音效、B-21 归位清 `TheFlag`）；② 本地每帧准星 `TraceUnderCrosshairs`（修复朝天射击 Bug，且结合 `ETeam` 区分敌我不再把队友染红）与 `InterpFOV`；③ 备弹映射表 `CarriedAmmoMap`。

#### A.3 伤害管线收口、`FGameplayEffectContext` 选型与 GameplayCue 体系
- **`UBlasterDamageExecCalc` 单一职责收口（彻底杜绝双重爆头与强耦合 GameMode）**：
  - **【双重爆头风险纠错】**：当前 `HitScanWeapon.cpp:36-47` 已在传参前预乘 `HeadShotDamage` 并同时打上 `Damage.Hit.HeadShot` Tag；若 `DamageExecCalc` 再次按该 Tag 乘以爆头倍率将导致**双倍爆头**。**统一契约**：所有武器（`HitScan`、`Shotgun`、`ProjectileBullet`、`LagCompensation`）一律传入**原始未乘倍率的 `BaseDamage`**（霰弹按身体弹丸/爆头弹丸分别传入或经 `SetByCaller` 传递 `Data.Damage.HeadShotMultiplier`，默认由 `DamageCauser` / `WeaponConfig` 提供），由 **`UBlasterDamageExecCalc`** 作为唯一计算点，严格执行一次：① 爆头倍率 -> ② 爆炸/距离衰减 -> ③ 团队友伤校验（直接读取双端 `ABlasterPlayerState::GetTeam()` 与友伤规则）-> ④ 可选 UnLua 赛制增伤钩子 -> ⑤ 输出最终 `IncomingDamage` 交由 `AttributeSet::PostGameplayEffectExecute` 执行护盾优先吸收。
  - **【解耦 `ABlasterGameMode` 硬依赖】**：当前 `BlasterAbilitySystemLibrary.cpp:51-64`（`L51-56` 判空拒绝、`L64` 调 `CalculateDamage`）若 `World->GetAuthGameMode<ABlasterGameMode>()` 为空就直接拒绝伤害，导致自动化测试世界或非标准关卡无法走通伤害管线。当友伤校验迁入 `UBlasterDamageExecCalc`（读 `ABlasterPlayerState::GetTeam()`）后，`ApplyBlasterDamage` 不再硬要求 `AuthGameMode` 必为 `ABlasterGameMode`（若存在则可选查询赛制修正钩子，不存在则按默认 FFA/Team 规则正常结算）。
- **`FGameplayEffectContext` 与 `ShotId` 架构明确（`BlasterAbilitySystemLibrary.cpp:73,109-123`）**：
  - 原生 `FGameplayEffectContext` **没有 `ShotId` 字段**。明确两种工程方案：
    - **方案一（推荐，零额外网络序列化开销）**：保持 `ShotId` 仅存于服务端命中防重放账本（`FBlasterShotLedger`）与反作弊日志中，**不塞入复制型 `FGameplayEffectContext`**——伤害本身是服务端权威 `Instant` GE，客户端无需从 GE Context 反读 `ShotId`。
    - **方案二（扩展备选，若需在 `DamageExecCalc` / `GameplayCue` / 服务端回调中携带自定义战斗元数据）**：派生 `FBlasterGameplayEffectContext`（启用 `TStructOpsTypeTraits` 的 `WithNetSerializer`/`WithCopy`，序列化 `ShotId`、`bIsHeadShot` 等）+ 派生 `UBlasterAbilitySystemGlobals` 覆写 `AllocGameplayEffectContext()`，并在 `Config/DefaultGame.ini` 的 **`[/Script/GameplayAbilities.GameplayAbilitiesDeveloperSettings]`** 中注册 `AbilitySystemGlobalsClassName=/Script/Blaster.BlasterAbilitySystemGlobals`（**注意 UE 5.5+/5.9 坑点**：`GameplayAbilitiesModule.cpp:31-35` 已只读取 `UGameplayAbilitiesDeveloperSettings`，写在旧 `[/Script/GameplayAbilities.AbilitySystemGlobals]` 下会被静默忽略）。
- **GameplayCue 体系（彻底替代零散 `NetMulticast` 并保障 Replay Scrub 幂等）**：
  - `GameplayCue.Hit`（瞬时 `Static` Cue）：替代 `MulticastPlayHitReact`，驱动受击蒙太奇、命中粒子、命中音效与屏幕受击反馈。
  - **`GameplayCue.Elim`（明确为持续型 `AGameplayCueNotify_Actor`，绑定在 `GE_State_Dead` 上）**：
    - `OnActive`：创建动态溶解材质实例、启动溶解时间轴并生成 `ElimBotComponent` 与淘汰音效；
    - `OnRemove`：恢复角色所属队伍材质（`SetTeamColor`）并销毁 `ElimBotComponent`、停止时间轴；
    - 由此保证在 Replay 时间轴任意向后回拖（Scrub 回死亡前）时角色材质与特效 100% 干净复原，无残留溶解或漂浮 ElimBot。
  - `GameplayCue.LeadCrown`（持续型 `AGameplayCueNotify_Actor`，绑定在 `GE_LeadCrown` 上）：替代 `MulticastGainedTheLead / MulticastLostTheLead`，领跑易主、重生、Late-Join 与 Replay 回拖完全一致。
  - `GameplayCue.Buff.Speed / Jump`（持续型）：Buff 期间拖尾/光环特效。
- **输入路由与网络同步优化**：
  - 修复 `UBlasterAbilitySystemComponent` 构造函数移除 `PrimaryComponentTick.bCanEverTick = false`（B-09）。
  - 在 `ABlasterCharacter` + `UBlasterAbilitySystemComponent` 实现 **EnhancedInput -> `UBlasterInputConfig` DataAsset -> `AbilityInputTagPressed/Released`**（Lyra 模式）。
  - 在 `Config/DefaultGameplayTags.ini` 开启 `FastReplication=True`。

---

### B. 需要以 UnLua 重构 / 接入的模块（详细设计）

> **接入前提与 Multi-PIE 隔离坑点**：
> 1. 复用 `StudyDemo` 中已通过 **UE 5.9 编译与自动化测试** 的 `Plugins/UnLua`（含 `UnLuaDefaultParamCollector` / `UnLuaEditor` / `Lua 5.4.3`），并遵循“**服务端权威配置、零高频 Tick**”原则。
> 2. **【Multi-PIE VM 隔离必填】**：必须在 `Config/DefaultUnLuaSettings.ini` 中配置 `EnvLocatorClass=/Script/UnLua.LuaEnvLocator_ByGameInstance`，否则 2P PIE 中服务端与客户端共享同一个全局 `FLuaEnv` 导致热更配置与全局表互相污染！
> 3. **【`UBlasterConfigSubsystem::Initialize()` 定位陷阱】**：实查 `UnLua/Private/LuaEnvLocator.cpp`，`ULuaEnvLocator_ByGameInstance::Locate(Object)` 仅对 `UGameInstance` 指针直接命中，对其他对象会通过 `Outer->GetWorld()->GetGameInstance()` 查找；而在 `UGameInstanceSubsystem::Initialize()` 阶段 `GetWorld()` 尚未就绪，若传入 `this` 会静默退化到共享默认 VM（`GetDefault()`）。因此 `UBlasterConfigSubsystem` 在 `Initialize()` 获取 Lua VM 时**必须传入 `GetGameInstance()` 而非 `this`**！

#### B.1 策划数值与配置中心（`Content/Script/Config/`）
由 C++ `UBlasterConfigSubsystem`（`UGameInstanceSubsystem`）在启动与热重载时拉取并做边界校验（服务端权威）：
- **`WeaponConfig.lua`**：按 `EWeaponType` 定义基础伤害 `Damage`、爆头倍率 `HeadShotMultiplier`、射速（`FireDelay`）、全自动开关、弹夹容量、初始/最大备弹、散射球半径、缩放 FOV、默认是否启用 SSR。
- **`PickupConfig.lua`**：回血/回盾总量与持续跳数、加速增量（站立/蹲伏）与时长、跳高增量与时长、刷新点冷却区间。
- **`MatchConfig.lua`**：FFA / Teams / CTF 三种模式的 `WarmupTime`、`MatchTime`、`CooldownTime`、击杀得分、夺旗得分、友伤开关、领跑皇冠阈值，以及 **`LobbyGameMode` 地图路径映射**（消灭 `LobbyGameMode.cpp:30-38` 硬编码路径）。

#### B.2 UI 业务编排层（`Content/Script/UI/`，配合 CommonUI）
参考 `StudyDemo/Content/Script/GASBlaster/UI/BlasterHUDController.lua` 的分层实践，**C++ 管控件树/CommonUI 输入栈/准星高频绘制，UnLua 管业务文案/状态映射/流程编排**：
- **`HUDController.lua`**：
  - 替代 `BlasterTypes/Announcement.h` 硬编码英文文案，实现 FFA / Teams / CTF 三模式阶段横幅、倒计时与结算排名文案（MVP / 红蓝胜负 / 夺旗贡献）。
  - 击杀播报（KillFeed）格式化（区分爆头、爆炸、自杀、连杀提示）与最大条数裁剪。
  - 高 Ping 告警提示、命中/爆头反馈提示文本。
- **`StartMenuController.lua` & `PauseMenuController.lua`**：
  - 大厅开房参数组装（模式切换、人数上限、地图选择）与 `UMultiPlayerSessionSubsystem` 异步错误码友好提示。
  - 局内暂停菜单（继续、切换第一/三人称、灵敏度快捷设置、安全退局——修复 B-20 死亡无 Pawn 期间无法退局问题）。

#### B.3 游戏模式规则钩子、轻量 GA 钩子与 GM 工具（`Content/Script/GameMode/`, `GAS/`, `Debug/`）
- **GameMode 规则钩子**：在 `ABlasterGameMode` / `ATeamsGameMode` / `ACaptureTheFlagGameMode` 暴露 `BlueprintNativeEvent`（`OnLuaPlayerEliminated`、`GetLuaDamageModifier`、`OnLuaFlagCaptured`、`EvaluateLuaMatchEnd`），无需重编 C++ 即可扩展“连杀加分、加时赛、落后追赶、全员狙击娱乐规则”。
- **GA 轻量钩子**：在 `UBlasterGameplayAbility` 基类预留 `OnLuaAbilityActivated / OnLuaHitConfirmed / OnLuaAbilityEnded`（仅在事件节点触发，严禁进入 Tick）。
- **GM 调试脚本（`Content/Script/Debug/GMCommands.lua`）**：封装联机测试高频命令（`give_weapon`、`add_buff`、`set_ammo`、`toggle_ssr_debug`、`sim_lag`、`end_match`）。

---

### C. 可以保留（仅轻量适配）的模块

以下模块实现清晰、性能敏感或已验证稳定，**切忌推倒重写**，仅做极简接口对齐：

1. **动画系统（`BlasterAnimInstance` + `Content/Blueprints/Character/Animation/*`）**：
   - 保留 8 向扫射（`YawOffset`）、转向倾斜（`Lean`）、原地转身（`TurnInPlace`）、AimOffset、FABRIK 左手贴合、右手枪口对齐和 6 套 Montage。
   - **适配点**：将 `bAiming` / `bUseFABRIK` / `bUseAimOffsets` 的查询源从 `CombatComponent::CombatState` 与 `bDisableGameplay` 切换为 `ASC->HasMatchingGameplayTag(...)`。
2. **角色相机、视角与受击盒骨架（`BlasterCharacter` 部分）**：
   - 保留第一/第三人称切换（`SwitchViewMode` + `FPShead` 插槽）、靠墙防穿模隐藏（`HideCameraIfCharacterClose`）、18 个部位 `HitCollisionBoxes` 骨骼挂载结构。
3. **EnhancedInput 资产（`Content/Blueprints/Character/Input/*`）**：
   - 保留现有 `IMC_BlasterIMC` 与 12 个 `IA_*` 资产，通过 `UBlasterInputConfig`（`DataAsset` 映射 `UInputAction -> FGameplayTag`）直接接入 GAS 输入路由。
4. **在线会话底层（`Plugins/MultiPlayerSession`）**：
   - 保留 `UMultiPlayerSessionSubsystem` 及其 UE 5.9 `SteamSockets` 会话能力（修正 `DefaultEngine.ini` 60Hz 与 Fallback 配置）；仅剥离替换插件内旧 UMG 视图 `UMenu`。
5. **关卡、基础场景与类型枚举**：
   - 保留 `StartMenu` / `Lobby` / `TransitionMap` / `BlasterMap` / `Teams` / `CaptureTheFlag` 地图，保留 `ATeamPlayerStart`、`AFlag`、`AFlagZone`、`ACasing`、`URocketMovementComponent`、`APickupSpawnPoint`（修 B-05/B-16/B-21/B-26 后）以及 `ETeam` / `ETurningInPlace` 枚举。
6. **GAS Phase 1 成果**：
   - 保留 `UBlasterAbilitySystemComponent`、`UBlasterAttributeSet` 核心结构、`UBlasterAssetManager`、`UBlasterAbilitySystemLibrary` 与 `GE_VitalInit.uasset`，增量演进。

---

### D. 重点优化与迭代升级模块（校招简历核心技术亮点）

#### D.1 SSR 延迟补偿（`LagCompensationComponent`）深度重构与反作弊闭环
1. **必修既有缺陷（B-02 / B-03 / B-08 / B-13 / B-23）**：
   - **B-02 & B-23**：修复 `ShotgunServerScoreRequest_Implementation` 错取受害者武器指针；对 `HitCharacters` 强制去重并限制 `HitLocations.Num() <= NumberOfPellets`，杜绝 N 倍伤作弊与碰撞盒恢复污染。
   - **B-03a/b**：修复 `GetFrameToCheck` 空包崩溃（增 `bool bValid` 与 `Find()` 校验，补齐 `ProjectileConfirmHit` 空指针判空）；修复 `InterpBetweenFrames` 除零与 `VInterpTo/RInterpTo` 跳帧，替换为 `FMath::Lerp` 与 `FQuat::Slerp`。
   - **B-03c**：**补充墙体遮挡校验**：在 `ConfirmHit / ShotgunConfirmHit / ProjectileConfirmHit` 回溯命中 `ECC_HitBox` 后，增加对 `ECC_WorldStatic` 的射线检测（`TraceStart -> HitPoint`），阻断穿墙击杀。
   - **B-08（修正根因）& B-13**：补齐 `ProjectileWeapon.cpp:41-77` 所有 `SpawnActor` 空指针检查，为 `BP_AssaultRifle`、`BP_RocketLauncher`、`BP_Grenade` 配置独立的非复制 SSR 投射物蓝图（显式设置 `bReplicates = false` 覆盖父类默认 `true`）；废弃武器实例上的 `HighPingDelegate` 脏开关，改由服务端基于攻击者当前 RTT 窗口动态决定是否允许 SSR。
2. **性能与数据结构升级**：
   - 将 `TDoubleLinkedList<FFramePackage>` + `TMap<FName, FBoxInformation>`（每帧 60Hz × N 玩家堆分配）重构为 **定长环形缓冲区（Fixed Ring Buffer）+ 固定数组 `FHitBoxSnapshot Boxes[18]`（按枚举索引）**，实现 Tick 期 **0 堆内存分配** 与高缓存命中率。
   - **进阶选项**：用纯数学 **OBB 射线求交** 替代 `MoveBoxes / ResetHitBoxes` 挪动场景 `UBoxComponent`，消除物理状态污染并支持并发校验。
3. **【核心架构修正】消解 1-RTT 悖论与跨 ActorChannel 乱序**：
   - **问题剖析**：① 客户端本地开火命中判定在 **T=0** 发生，此时不可能提前拿到服务端在 `GA_Fire` 签发的 `ShotId`（**1-RTT 悖论**）；② **`ASC` 挂载在 `ABlasterPlayerState`**，而 **`LagCompensationComponent` 挂载在 `ABlasterCharacter`**，分属不同 `ActorChannel`，网络丢包重传时两个 RPC（`PlayerState` 的技能激活与 `Character` 的 `ServerScoreRequest`）**无法保证到达顺序**。
   - **Lyra / GAS 标准同通道方案**：
     1. 客户端本地预测激活 `GA_Fire` 时生成单调递增 **`ClientShotId`**，并与该次预测的 **`FPredictionKey`** 绑定；
     2. 客户端将命中候选信息（`HitCharacters` / `TraceStart` / `HitLocations` / `InitialVelocity` / `ClientHitTime` / `ClientShotId`）封装进自定义 **`FGameplayAbilityTargetData`**，经 `ASC->CallServerSetReplicatedTargetData`（或 `ServerTryActivateAbilityWithEventData`）**在同一 `PlayerState` ActorChannel 上随 `GA_Fire` 原子发送**；
     3. 服务端在 `GA_Fire` 同一通道按序执行：① 射速节流与权威扣弹；② 校验/消费 `(ClientShotId, PredictionKey)` 防重放账本（并校验单发最大弹丸数与 RTT 钳制合法 `HitTime` 窗口，收缩 `MaxRecordTime` 从 `4.0s` 至 `0.5s~1.0s`）；③ 调用 `LagCompensationComponent` 执行回溯 + 墙体遮挡验证；④ 确认后直调 `UBlasterAbilitySystemLibrary::ApplyBlasterDamage`（传原始 `Damage` + `bIsHeadShot` + `HitResult`）。
     4. 彻底消灭 1-RTT 阻塞、跨通道乱序以及独立 `ServerScoreRequest` RPC 重放攻击面！
4. **时间同步平滑**：
   - 将 `ABlasterPlayerController::ClientReportServerTime` 的单次 `RTT/2` 升级为 **滑动窗口中位数滤波（最近 5~8 次采样取中位数）**，抑制瞬时网络抖动；同步修正 `CheckPing` 毫秒阈值（如 `150.f~200.f` ms，修复 B-12 误用 `50.f`）。

#### D.2 UI 架构升级：Lyra 风格 CommonUI（CUI）+ 事件驱动解耦
参考 `StudyDemo` 已验证的 3 控件极简 CommonUI 架构，扩展为覆盖全流程的 4 层栈体系：
- **`UBlasterPrimaryLayout`**（根容器，按 GameplayTag 管理 4 个 `UCommonActivatableWidgetStack`）：
  - `UI.Layer.Game`：常驻战斗 HUD（`UBlasterHUDLayout`，集成血盾、弹药、手雷、红蓝比分、倒计时、击杀播报、高 Ping 警告、`NativePaint` 动态准星，以及**狙击镜覆盖层**——由 `State.Combat.Aiming` Tag + 狙击枪类型事件驱动显隐，**绝不压入 `GameMenu` 栈**）。
  - `UI.Layer.GameMenu`：局内浮层（计分板 Tab、结算板 `WBP_MatchSummary`、Replay 回放控制条）。
  - `UI.Layer.Menu`：模态菜单（`UBlasterPauseMenu` 取代旧 `UReturnToMainMenu`，修复 B-20；`UBlasterStartMenu` 升级 `MultiPlayerSession` 的 `UMenu`）。
  - `UI.Layer.Modal`：二次确认框/网络断线提示弹窗。
- **彻底解耦 `ABlasterPlayerController` / `ABlasterHUD` / `UOverheadWidget`**：
  - 在 `DefaultEngine.ini` 配置 `GameViewportClientClassName=/Script/CommonUI.CommonGameViewportClient` 与 `[ConsoleVariables]` 下的 UE 5.9 CommonUI 焦点 CVar（**必须写在 `DefaultEngine.ini` 而非 `DefaultGame.ini`**，详见三.D.4），通过 `GetDesiredInputConfig()` 自动完成 `Game <-> Menu` 输入模式、光标与焦点切换，删除所有手写 `SetInputMode`。
  - 引入事件驱动 **`UBlasterHUDViewModel`**（订阅 ASC 属性/Tag、PlayerState 分数/死亡、GameState 红蓝比分/领跑者），**在先迁出 `Character::PollInit` 的 4 项非 UI 职责后**，彻底删除 `PlayerController::PollInit`（7 组 `bInitialize*`）与 `Character::PollInit`，修复 B-07/B-12/B-15/B-17。
  - 将 `UOverheadWidget` 改为监听 `PlayerState` 就绪与队伍变更事件，淘汰 `NameRetryTimerHandle` 定时重试并修复 `NativeDestruct` 重入（B-20）。

#### D.3 UE Replay 战局回放系统（含书签回放与 `Mixed` ASC 幂等约束）
- **核心能力**：基于 UE 原生 `UDemoNetDriver` + **内置 Runtime 模块 `LocalFileNetworkReplayStreaming`**（**非插件**）实现整局自动录制、回放列表浏览、关键事件书签（击杀/爆头/夺旗通过 `UDemoNetDriver::AddEvent` 写入时间戳）与回放控制条（播放/暂停、0.25x~2x 倍速、进度条 Scrub、自由/切换观战视角）。
- **本项目实查特有的 5 个 Replay 关键坑点（面试高含金量）**：
  1. **`DefaultEngine.ini` `DemoNetDriver` 被清空坑**：现有配置含 `!NetDriverDefinitions=ClearArray` 且仅补回了 `GameNetDriver`，必须显式补回 `DemoNetDriver` 定义，否则录制/回放直接启动失败。
  2. **专有回放控制器**：Replay 播放默认使用 `ReplaySpectatorPlayerControllerClass` 而非 `ABlasterPlayerController`，需配置轻量 `ABlasterReplayPlayerController` 并在其中挂载 CommonUI 回放控制条（`UI.Layer.GameMenu`），同时消除 `BlasterGameState` 对 `GetFirstPlayerController()` 必为 `ABlasterPlayerController` 的硬假设（B-15）。
  3. **`GameplayCue.Elim` 必须为持续型 `AGameplayCueNotify_Actor`（挂载于 `GE_State_Dead`）**：`OnActive` 启动溶解材质与生成 `ElimBotComponent`，`OnRemove` 恢复队伍材质并销毁 `ElimBotComponent`；配合 `GameplayCue.LeadCrown` 与 Replicated `Team`，确保时间轴任意快进/回拖（Scrub）100% 幂等、不留残留溶解材质或漂浮 ElimBot。
  4. **`Mixed` ASC 复制模式在服务端 Replay 中的限制**：`EGameplayEffectReplicationMode::Mixed` 仅向 Owning Client 完整复制 `ActiveGameplayEffects`，服务端录制的 Replay（及模拟代理视角）**不会记录完整的 `ActiveGameplayEffects` 列表**，但会完整记录 `MinimalReplicationGameplayCues`、`MinimalReplicationTags` 与 Replicated Attributes。因此回放端视觉表现与状态展示必须以 **Cue / Replicated Tags / Replicated Attributes** 为准，不可依赖遍历远端玩家的 `ActiveGameplayEffects`（若回放观战 UI 需显示任意玩家精确 Buff 剩余时长，可同步轻量 UI 状态或评估回放专用复制策略）。
  5. **非复制 SSR 投射物在服务端录像中不可见**：服务端录制时客户端本地生成的非复制 SSR 投射物不进入录像流，需通过开火 `GameplayCue`（弹道/枪口表现）或服务端弹道表现代理保证回放弹道完整可见。

#### D.4 工程质量、UE 5.9 完整配置清单与自动化验证
- **UE 5.9 插件 / 模块 / 配置变更清单（逐项实操必填，已全部源码核验）**：
  1. **`Blaster.uproject`**：
     - 新增启用 `"UnLua"`、`"CommonUI"`（**切勿添加**不存在的插件 `LocalFileNetworkReplayStreamer`——回放流为内置 Runtime 模块）。
  2. **`Source/Blaster/Blaster.Build.cs`**：
     - 新增依赖：`"CommonUI"`, `"CommonInput"`, `"Slate"`, `"SlateCore"`, `"UnLua"`, `"Lua"`, `"NetworkReplayStreaming"`, **`"LocalFileNetworkReplayStreaming"`**。
  3. **`Config/DefaultEngine.ini`**：
     - `[/Script/Engine.Engine]`：新增 `GameViewportClientClassName=/Script/CommonUI.CommonGameViewportClient`（缺此项 CommonUI 输入路由失效）。
     - `[/Script/Engine.GameEngine]`（修正原 L100-L101 拼写错误并补回 `DemoNetDriver`）：
       ```ini
       [/Script/Engine.GameEngine]
       !NetDriverDefinitions=ClearArray
       +NetDriverDefinitions=(DefName="GameNetDriver",DriverClassName="/Script/SteamSockets.SteamSocketsNetDriver",DriverClassNameFallback="/Script/OnlineSubsystemUtils.IpNetDriver")
       +NetDriverDefinitions=(DefName="DemoNetDriver",DriverClassName="/Script/Engine.DemoNetDriver",DriverClassNameFallback="/Script/Engine.DemoNetDriver")
       ```
     - 新增 **`[/Script/SteamSockets.SteamSocketsNetDriver]`**（因 `USteamSocketsNetDriver` 直接继承 `UNetDriver` 默认仅 30Hz，不继承原 L113-L114 `IpNetDriver` 的 60Hz）：
       ```ini
       [/Script/SteamSockets.SteamSocketsNetDriver]
       NetServerMaxTickRate=60
       ```
     - 新增 **`[ConsoleVariables]`**（UE 5.9 CommonUI 焦点修复 CVar；实查 UE 5.9 `ConfigCacheIni.cpp:7012-7018`，`LoadConsoleVariablesFromINI()` **仅读取 `DefaultEngine.ini` 与编辑器 `DefaultEditor.ini`，不读取 `DefaultGame.ini`**，切勿照搬 `StudyDemo/Config/DefaultGame.ini` 导致静默失效）：
       ```ini
       [ConsoleVariables]
       CommonUI.CheckKeyboardFocusAndParentage=1
       CommonUI.DisallowUserFocusedWidgetForPendingFocusRecipient=1
       CommonUI.FallbackToDesiredOnAutoRestoreFailure=1
       ```
  4. **`Config/DefaultGame.ini`**（解决原 L63 `bCookMapsOnly=True` 漏 Cook 与 UnLua 脚本打包白名单；注：`[/Script/CommonUI.CommonUISettings]` 与 `GameplayCueNotifyPaths` 已存在）：
     ```ini
     [/Script/UnrealEd.ProjectPackagingSettings]
     +DirectoriesToAlwaysCook=(Path="/Game/Blueprints/AbilitySystem")
     +DirectoriesToAlwaysCook=(Path="/Game/Blueprints/UI")
     +DirectoriesToAlwaysStageAsUFS=(Path="Script")
     +DirectoriesToAlwaysStageAsUFS=(Path="../Plugins/UnLua/Content/Script")
     ```
     *(注：若采用方案二自定义 `FBlasterGameplayEffectContext`，在 **`[/Script/GameplayAbilities.GameplayAbilitiesDeveloperSettings]`** 中补充 `AbilitySystemGlobalsClassName=/Script/Blaster.BlasterAbilitySystemGlobals`——UE 5.9 `GameplayAbilitiesModule.cpp:31-35` 不再读取旧 `[/Script/GameplayAbilities.AbilitySystemGlobals]` 的该项。)*
  5. **`Config/DefaultUnLuaSettings.ini`**（新增文件，保障 Multi-PIE VM 隔离）：
     ```ini
     [/Script/UnLua.UnLuaSettings]
     EnvLocatorClass=/Script/UnLua.LuaEnvLocator_ByGameInstance
     ```
  6. **`Config/DefaultGameplayTags.ini`**：将 `FastReplication=False` 改为 `FastReplication=True`。
- **自动化测试套件（参考 `StudyDemo/GASBlasterTests.cpp`）**：
  - 使用 UE Automation Test 框架覆盖核心无回归契约：① 护盾优先吸收与溢出扣血；② 单次爆头倍率（验证无双重乘法）+ `ExplodeDamage` 墙体遮挡与衰减；③ 加速 Buff (`AddBase`) + 多重比例减速 (`MultiplyCompound`) 叠加、过期恢复与死亡 `Effect.ClearOnDeath` 清理（保留 `GE_LeadCrown`）；④ 进入死/禁/持旗时活跃 GA 被显式 `CancelAbilities`；⑤ SSR RingBuffer 边界（`HitTime == Older` / `< Oldest` / 除零 / 穿墙拒判 / `HitCharacters` 去重 / `(ClientShotId, PredictionKey)` 防重放）；⑥ CommonUI `UI.Layer.Game <-> UI.Layer.Menu` 输入路由与狙击镜显隐；⑦ UnLua Multi-PIE `ByGameInstance` VM 隔离与配置热重载；⑧ 团队模式自杀不加分、友伤归零与 CTF 旗帜归位 `TheFlag` 清空。
- **性能与网络观测**：使用 **Unreal Insights** 与 **Network Profiler** 记录重构前后（含 SteamSockets 30Hz->60Hz 修复后）的 `ServerTick` 耗时、SSR 每帧堆分配次数、角色同步带宽（开启 `FastReplication` + 同通道 TargetData + 去除高频 Cooldown GE 后对比），沉淀为可量化数据。
- **资产清理（低优先级）**：逐步将旧 `Cascade` 粒子替换为 `Niagara` 并移除 `Cascade` 插件依赖；清理代码中残留的 `AddOnScreenDebugMessage` 与死代码。

---

## 四、分阶段实施路线图（增量可运行）

每个阶段结束时工程均保持**可编译、可 2P Listen Server 联机运行**，避免大爆炸重写导致长期不可用：

| 阶段 | 预估周期 | 核心交付物 | 阶段验收标准（Definition of Done） |
| --- | --- | --- | --- |
| **Phase 0：止血与基线清理** | 0.5~1 周 | 集中修复 B-01 ~ B-26 中立即可修的高危 Bug（开启 `Team` 复制、修霰弹 SSR 武器指针/去重/空包崩溃、补 `ProjectileWeapon` 空判与非复制 SSR 投射物蓝图 `bReplicates=false`、修 ASC Tick、修 `TeamsGameMode` 登出与自杀计分、修 `Flag::ResetFlag` 清 `TheFlag` 与 `EWS_Initial`、修 `ServerLaunchGrenade` 校验、`FinishSwapAttachWeapons` 判空、`Weapon` 客户端重叠/误清、`ProjectileGrenade`/`Pickup` 切图误爆与 `Casing`/`PickupSpawnPoint` 泄漏、修 `HandleCooldown`/`CheckPing`/`SetHUDTime`/朝天射击）；同步修 `DefaultEngine.ini` SteamSockets 60Hz 与 Fallback 拼写；打基线 Git Tag | 2P Listen Server 60Hz 下团队染色同步、朝天射击与投射物 SSR 正常；霰弹 SSR 伤害准确且重复指针/空帧不崩溃；CTF 归位后死亡不再二次丢旗；切图不再爆手雷/拾取特效 |
| **Phase 1：GAS 全面接管战斗与 Buff** | 1.5~2 周 | 扩展 `AttributeSet`（`MoveSpeed`/`CrouchSpeed`/`JumpZVelocity` + `JumpZ` 同步）+ `CMC` 预测对齐（方案 A/B）；UE 5.9 GE 族（`MultiplyCompound` + `UTargetTagsGameplayEffectComponent` + 避开 `SetStackingType` 编译坑）替换 `BuffComponent` 与 `State.Dead`/`State.Flag.Carrying`；持久 ASC 死亡清理契约（`Effect.ClearOnDeath` + `bStartupAbilitiesGiven`）与显式 `CancelAbilities`；5 个核心 GA + 非 GA 输入 Tag 守卫；重写 `AProjectile::ExplodeDamage()`（重叠 + LOS + 衰减）+ 统一武器传原始 `Damage` 给 `DamageExecCalc` + 解耦 `ApplyBlasterDamage` 硬依赖 `ABlasterGameMode`；持续型 `GameplayCue.Elim` (`AGameplayCueNotify_Actor`) 与 `LeadCrown`；迁出 `Character::PollInit` 4 项非 UI 职责；开启 `FastReplication=True` 后移除 `ReceiveDamage` 桥接 | `BuffComponent` 与 `ReceiveDamage` 删除；全武器与爆炸统一走 GAS 单次结算无双倍爆头；加速+开镜移速叠加无回弹；死亡/持旗立刻打断正在运行的 GA；重生不重复授能且正确保留皇冠/清理单命 Buff |
| **Phase 2：SSR 重构与同通道反作弊闭环** | 1 周 | RingBuffer + 18 槽位定长数组零分配改造；`Lerp/Slerp`；墙体遮挡检测；客户端 `ClientShotId` + `FPredictionKey` 封装进 `FGameplayAbilityTargetData` 随 `GA_Fire` 同 `PlayerState` 通道原子送达（消解 1-RTT 悖论与跨通道乱序）+ 服务端防重放账本 + RTT 钳制；时间同步滑动中位数滤波；清理 `HighPingDelegate` 脏状态 | 模拟高延迟（`Net PktLag=150`）与丢包下命中准确、无乱序丢判、穿墙被拒、伪造/重放 RPC 被拦截；SSR 每帧 0 堆分配 |
| **Phase 3：UnLua 接入与配置/规则脚本化** | 1~1.5 周 | 迁移 `StudyDemo` UE 5.9 `UnLua` 插件；新增 `DefaultUnLuaSettings.ini`（`LuaEnvLocator_ByGameInstance`）并确保 `UBlasterConfigSubsystem::Initialize()` 传 `GetGameInstance()` 定位 VM；补齐 `DefaultGame.ini` 2 条 UFS 打包路径；落地 `Weapon/Pickup/MatchConfig.lua`（接管 `LobbyGameMode` 地图映射）；GameMode 与 GA 轻量事件钩子；`GMCommands.lua` | 2P Multi-PIE 下双端 Lua VM 完全隔离；修改 Lua 配置热重载后武器数值/赛制立即生效；零 Lua Tick；FFA/Teams/CTF 三模式完整跑通 |
| **Phase 4：CommonUI（CUI）+ UnLua UI 编排** | 1~1.5 周 | 配置 `CommonGameViewportClient`、CommonUI 焦点 CVar 与 `DirectoriesToAlwaysCook`；`PrimaryLayout` 4 层栈（狙击镜内置于 `UI.Layer.Game` 的 `HUDLayout`）；`PauseMenu` / `StartMenu` / `Modal`；事件驱动 ViewModel 彻底删除 `PlayerController::PollInit` 与 `Character::PollInit`，清零 `ElimMessages` 泄漏；`OverheadWidget` 事件化；Lua 驱动播报/结算/菜单 | ESC/手柄导航输入路由无缝切换；开镜狙击镜不干扰输入栈；死亡读秒期可正常退局；`PollInit` 轮询清零；打包 Cook 不漏 GAS/UI 资产 |
| **Phase 5：Replay 回放 + 自动化测试 + 量化调优** | 1 周 | `DefaultEngine.ini` 补回 `DemoNetDriver`；`Blaster.Build.cs` 接入 `LocalFileNetworkReplayStreaming`；`BlasterReplaySubsystem` + 击杀/爆头/夺旗书签 + `BlasterReplayPlayerController` + CommonUI 回放条；验证 `Mixed` ASC 下 `GameplayCue.Elim` (`OnActive/OnRemove`) 与 `LeadCrown` Scrub 幂等；全套 Automation Tests；Insights/NetProfiler 压测报告 | 可录制并回放完整对战，前后 Scrub 不留残留溶解材质/ElimBot；自动化测试全绿；产出重构前后性能与带宽量化对比报告 |

---

## 五、目标目录规划（预览）

```text
MultiPlayerNetGame/
├── docs/
│   └── refactor_architecture.png      # 目标架构蓝图
├── Config/
│   ├── DefaultEngine.ini              # CommonGameViewportClient / SteamSockets 60Hz / DemoNetDriver / CommonUI Focus CVars
│   ├── DefaultGame.ini                # AlwaysCook (GAS+UI) / AlwaysStageAsUFS (UnLua) / DeveloperSettings(可选)
│   ├── DefaultGameplayTags.ini        # FastReplication=True
│   └── DefaultUnLuaSettings.ini       # [新增] EnvLocatorClass=LuaEnvLocator_ByGameInstance
├── Plugins/
│   ├── MultiPlayerSession/            # [保留] SteamSockets 会话子系统（剥离旧 UMenu 视图）
│   └── UnLua/                         # [新增] 从 StudyDemo 移植 UE 5.9 适配版
├── Content/
│   ├── Script/                        # [新增] UnLua 脚本根目录（已纳入 AlwaysStageAsUFS）
│   │   ├── Config/                    # WeaponConfig.lua / PickupConfig.lua / MatchConfig.lua
│   │   ├── GameMode/                  # BlasterGameMode.lua / TeamsRules.lua / CTFRules.lua
│   │   ├── GAS/                       # GA 轻量扩展钩子
│   │   ├── UI/                        # HUDController.lua / StartMenuController.lua / PauseMenuController.lua
│   │   └── Debug/                     # GMCommands.lua
│   └── Blueprints/
│       ├── AbilitySystem/             # GE_* / GA_* / GC_* / DA_InputConfig（已纳入 AlwaysCook）
│       └── UI/                        # CommonUI 蓝图皮肤与样式资产（已纳入 AlwaysCook）
└── Source/Blaster/
    ├── AbilitySystem/                 # ASC / AttributeSet / ExecCalc / Abilities / Effects / Cues / InputConfig
    ├── BlasterComponents/             # EquipmentComponent(瘦身后Combat) / LagCompensationComponent(重构版) / BlasterCMC
    ├── Replay/                        # [新增] BlasterReplaySubsystem + ReplayPlayerController + 书签接口
    ├── UI/                            # [新增] CommonUI 4 层布局 + ViewModel（逐步替代旧 HUD/*）
    ├── Tests/                         # [新增] Automation Tests（GAS/SSR/CommonUI/UnLua/Teams/CTF）
    └── ...                            # 保留 Character / Weapon / Pickups / GameMode / GameState / PlayerState
```

---

## 六、风险与回滚策略

1. **GAS 预测、同通道 TargetData 与视觉一致性风险**：客户端预测开火/播蒙太奇的同时经 `FGameplayAbilityTargetData` 提交 `(ClientShotId, PredictionKey)` 与命中候选数据；若服务端因墙体遮挡或超时拒判，需保证视觉表现平滑不产生回滚抖动（方案：开火表现与音效本地立即执行，命中反馈图标与扣血结算严格以服务端确认后的 Cue/Attribute 驱动；彻底废弃 `AWeapon` 旧 `Sequence` 预测以防双轨冲突）。
2. **UE 5.9 蓝图资产兼容性与打包遗漏风险**：
   - 删除 `ABlasterCharacter` / `UCombatComponent` 旧 UPROPERTY 或 C++ AnimNotify 入口（`FinishReloading`、`ShotgunShellReload`、`LaunchGrenade`、`ThrowGrenadeFinished`、`FinishSwap`、`FinishSwapAttachWeapons`、`ShowSniperScopeWidget`）前，先在 Unreal Editor 审计 `ABP_BlasterABP`、`BP_BlasterCharacter`、`BP_TeamGameMode`、`GE_VitalInit` 的蓝图引用，保留 `Deprecated` 过渡期再清理；
   - 因 `DefaultGame.ini` 开启了 `bCookMapsOnly=True`，Phase 1/3/4 每增一类动态加载的 GE/GA/Cue/CommonUI 蓝图或 Lua 脚本目录，必须做一次打包（Cook + Package）冒烟测试验证不缺资产。
3. **UnLua 联机双端一致性与 Multi-PIE 隔离风险**：严格限定影响权威数值与赛制的 Lua 配置（`WeaponConfig.lua` / `PickupConfig.lua` / `MatchConfig.lua`）以服务端加载为准，客户端仅接收同步结果或只读展示信息；通过 `LuaEnvLocator_ByGameInstance` + `Locate(GetGameInstance())` 保障 Multi-PIE 与双端独立 VM，严禁依赖全局静态 Lua 状态。
4. **Replay、`Mixed` ASC 与 SteamSockets 兼容性**：在 `DefaultEngine.ini` 的 `!NetDriverDefinitions=ClearArray` 后同时保留 `GameNetDriver`（`SteamSocketsNetDriver`，含 60Hz 配置与 `IpNetDriver` Fallback）与 `DemoNetDriver`（`Engine.DemoNetDriver`）；回放端状态严格依赖持续型 `GameplayCue`、Replicated Tags 与 Replicated Attributes，不依赖 `Mixed` 模式下不完整复制的 `ActiveGameplayEffects`，并在 2P Listen Server 下专项验证录像录制与回放不干扰 Steam 会话生命周期。

---

## 七、重构完成后的简历与面试核心亮点（参考提炼）

1. **GAS 全链路重构与 UE 5.9 工程细节把控**：基于 `PlayerState` 持久 ASC（`Mixed` 复制 + `FastReplication` + `Effect.ClearOnDeath` 清理契约 + 显式 `CancelAbilities`）与 `AttributeSet + DamageExecCalc + 持续型 GameplayCue`，将 900+ 行耦合战斗组件与 `BuffComponent` 重构为 Tag 驱动技能状态机；精准应用 UE 5.9 `MultiplyCompound` 聚合公式、重写爆炸 LOS 伤害管线、规避高频开火 GE 抖动与 `SetStackingType` 编译坑并对齐 `CMC` 移动预测。
2. **工业级 SSR 延迟补偿与同通道反作弊闭环**：系统排查修复 26 项联机源码漏洞（含投射物 SSR 空指针、霰弹重复指针刷倍伤、手雷 RPC 无限刷、旗帜归位悬空引用与 SteamSockets 30Hz 瓶颈），将双链表 + TMap 重构为定长 RingBuffer 零分配结构，引入墙体遮挡防穿墙、同 `PlayerState` 通道 `FGameplayAbilityTargetData`（`ClientShotId` + `FPredictionKey`）彻底消解 1-RTT 悖论与跨 ActorChannel 乱序，打通与 GAS 权威伤害管线的闭环。
3. **C++ / UnLua 清晰分层与 Multi-PIE 隔离**：以零 Tick、服务端权威边界接入 UE 5.9 UnLua，落地 `LuaEnvLocator_ByGameInstance` 多端 VM 隔离（避开 `UGameInstanceSubsystem::Initialize` 世界为空陷阱），实现武器/拾取/赛制/地图热更配置、GameMode 规则钩子与 UI 业务编排解耦。
4. **Lyra 风格 CommonUI + Replay 战局回放**：构建 GameplayTag 驱动的 4 层 CommonUI 栈（狙击镜归属 `UI.Layer.Game`）与事件驱动 ViewModel 彻底消除 `PollInit` 轮询，并基于内置 `LocalFileNetworkReplayStreaming` 与 `UDemoNetDriver` 实现击杀/夺旗书签回放，通过持续型 `AGameplayCueNotify_Actor`（`OnActive/OnRemove`）保障 `Mixed` ASC 下回放时间轴 Scrub 100% 幂等。
