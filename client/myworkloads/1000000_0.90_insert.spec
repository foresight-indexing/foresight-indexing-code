# Yahoo! Cloud System Benchmark
# Workload A: Update heavy workload
#   Application example: Session store recording recent actions
#                        
#   Read/update ratio: 50/50
#   Default data size: 1 KB records (10 fields, 100 bytes each, plus key)
#   Request distribution: zipfian

threadcount=16

recordcount=1000000
operationcount=50000000
workload=com.yahoo.ycsb.workloads.CoreWorkload
zipfianconstant=0.90

insertorder=ordered

fieldcount=1
readallfields=false

readnumkeyproportion=0.999
insertnumkeyproportion=0.001
readproportion=0
updateproportion=0
scanproportion=0
insertproportion=0

requestdistribution=zipfian

