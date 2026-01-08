1. put的性能分析
2. 如何与机器本身的缓存竞争？ // 遗留问题
3. 以LPM为单位贪心、卸载？（寻找每个key被包含在key所属节点范围内的最大lpm，以这个为单位去贪心）：可以优化缓存使用效率，以及可能可以优化贪心算法的速度

目前遇到的问题：
优化查询过后服务端性能接近客户端性能，需要想办法再优化客户端
1M nodes, offload 3200
offloaded：不带插入大于5100KTPS，上限未知
no offload：4000KTPS
客户端：带插入的版本只有4000KTPS，不带插入的版本是5100KTPS，此时不知道瓶颈是客户端还是服务器

ctree本身也会对性能造成影响，我们需要对比的是一颗什么都没有的btree和我们的版本。这个可以把ctree并入btree来完成，但仍然会有一定影响。但是完成工作量十分巨大。

插入的性能分析：
目前概况
1M nodes, offload 3200, 1/1000 insert
0 offload nodes，包含我们的更新代码：925KTPS
0 offload nodes，不包含我们的更新代码：3602KTPS
3200 offload nodes，包含我们的更新代码：1457KTPS

0 offload nodes，包含更新代码，删去agent调用：3558KTPS
实际上大部分的资源消耗都是来自于agent

TODO：
异步agent call
服务端过滤失效指针
hollow prefix过滤掉