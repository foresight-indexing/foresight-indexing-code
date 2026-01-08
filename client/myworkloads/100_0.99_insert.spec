# Yahoo! Cloud System Benchmark
# Workload A: Update heavy workload
#   Application example: Session store recording recent actions
#                        
#   Read/update ratio: 50/50
#   Default data size: 1 KB records (10 fields, 100 bytes each, plus key)
#   Request distribution: zipfian

threadcount=16

recordcount=100
operationcount=200
workload=com.yahoo.ycsb.workloads.CoreWorkload

insertorder=ordered

fieldcount=1
readallfields=false

readnumkeyproportion=0.9
insertnumkeyproportion=0.1
readproportion=0
updateproportion=0
scanproportion=0
insertproportion=0

requestdistribution=zipfian

