# 感想
4.18 ~ 5.15 历时不到一个月跟完了，虽然很多是因为已经跟过 Slash 了所以快进和跳过了不少，但是有些流程和细节还是有点走马观花的，后续会完善笔记并上传。总的来说这个课程的精华就是在网络同步部分了，其他的小细节可以不用纠结很多。
- - -
跟教程使用的 ue 版本是 5.6，比教程所使用的版本高了不少，所以会遇到一些 api 过旧报警告，或者方法被弃用的情况，不过都是少数，总的来说高版本 ue 不用太过担心

# 遇到的问题
- 至少 ue 5.6 往上的版本需要在插件中启用 online subsystem steam 的同时还要启用 SteamSockets 插件
- 并且DefaultEngine.ini 文件中与课程有出入的：
```c++
[/Script/Engine.GameEngine]

!NetDriverDefinitions=ClearArray

+NetDriverDefinitions=(DefName="GameNetDriver",DriverClassName="/Script/SteamSockets.SteamSocketsNetDriver",DriverClassNameFallback="/Script/SteamSockets.SteamNetSocketsNetDriver")
```
> 注意要一模一样，不用多加官方文档中的 `bInitServerOnClient=true`
- 我的插件代码原本是完全复制粘贴老师仓库里的 `https://github.com/DruidMech/MultiplayerCourseMenuSystem` ，但是在一开始没启用 SteamSockets 时，一直只能 host ，没办法 join 到其他人，所以就开始猛猛 vibe coding 加了很多调试信息，如果开了SteamSockets 插件还是不行的话可以试试用我的插件代码
- 还有一个小问题就是 flagzone 的检测代码，因为我没有用课程同款的素材和动作，导致一直是角色先触碰到 overlap 的区域导致检测不到 flag，所以如果有类似问题可以参考我的代码
- 最后是武器的素材包，现在的 fab 商店找不到了，想要用课程同款的可以私信我要压缩包（虽然我也是找群 u 要的）
- 5.21 修复 ： 朝天空或者超远距离的目标开火时，子弹会飞向世界原点，原因是cobatcomponent里HitTarget的设置，可以这样写`HitTarget = TraceHitResult.bBlockingHit ? TraceHitResult.ImpactPoint : End;`,然后在Tick里删掉`HitTarget = TraceHitResult.ImpactPoint;`