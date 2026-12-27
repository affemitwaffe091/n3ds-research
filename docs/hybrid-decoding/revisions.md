# Hybrid source revision mapping

[Hybrid guide](./)

Commit subjects are historical labels, not independent evidence of qualification. Identical commits across worktrees appear once.

| Original tree | HEAD |
|---|---|
| ani1080-hybrid-lab | `25f29dcc81e4cfd7de7ede914200119c544c5a3a` |
| ani1080-lab | `97e991adf063bdcb454ee0587d18dd87d88ef5ee` |
| ani1080-wifi-integration | `0cd49a364bd1b86ffc2f5dee829736e816fb3c59` |
| ani1080-r148-long-stream | `d2b4a978fd0fe9f64733ef59ca704e4c26233b6a` |
| ani1080-independent-hybrid | `980246705e40cd258bdb73a11c78a2e5c4a62ea2` |
| ani1080-independent-shared | `7ef48edbb7c1cee98221e34881a380ff949af365` |

## Revision history

Tree numbers refer to the table above in order.

| Commit | Subject | Trees |
|---|---|---|
| `97e991adf063bdcb454ee0587d18dd87d88ef5ee` | r122: reclaim redundant metadata budget and log actual compressed queue occupancy | 2, 3, 4, 5, 6 |
| `ef4cc6b703b8bd73001108b4035b4e862c3f583b` | r121: preallocate reusable serial-checked reference metadata blocks | 2, 3, 4, 5, 6 |
| `cd0d06aeeca8de87d3b5c11d31960ddcc0e4b217` | r120: capture online reference metadata allocation failure | 2, 3, 4, 5, 6 |
| `06046c4f18fc604cca5eada4b7ae6d0be75f7cd5` | r120: preserve completed physical 32/40/48 pause and seek qualification | 2, 3, 4, 5, 6 |
| `6f1d936431b5ecf29c4ad8d05e11965c7a63121a` | r120: verify first fault latch with physical pre-exchange injection | 2, 3, 4, 5, 6 |
| `417faed3be0b133e3ce53042ac3a0ef1f6ee2b20` | r120: latch first hybrid failure and add occupancy pause/seek stress QA | 2, 3, 4, 5, 6 |
| `109074a0cda9e9f153fab2a6ab1703a3f35538f9` | r119: preserve online 40/48 capacity trials and pause-confounded result | 2, 3, 4, 5, 6 |
| `fb1b839be7978022ab86d8055ab455b076d7d0c0` | r119: qualify 32/40/48 pools with matched physical replay | 2, 3, 4, 5, 6 |
| `09e80b0d14e784f0e0449c4af8a3e2bb500ffd98` | r119: extend bounded presentation pools to 48 with memory guard and residency telemetry | 2, 3, 4, 5, 6 |
| `dd841fe61ebc3e93aedb287fed9bc138ed70cbfe` | r118c: qualify combined texture pools and measure lifetime occupancy | 2, 3, 4, 5, 6 |
| `b43c4b0515b4b6c06aced48e6e1154cb8258bc4b` | r118c: stage sparse metadata pool combinations and lifetime-aware placement QA | 2, 3, 4, 5, 6 |
| `3ba229834f3331406a0599a46131dc406ca9d728` | r118b: qualify reduced metadata writes and eight VRAM textures; model fixed residency | 2, 3, 4, 5, 6 |
| `7dbd395d6cb514a9d652ecdafe05c53118b55ef5` | r118b: stage guarded VRAM and metadata contention candidates | 2, 3, 4, 5, 6 |
| `53667ff96f6c77e578bdda749e2453f0ebb6d1a5` | r118a: qualify mixed texture residency and isolate video draw contention | 2, 3, 4, 5, 6 |
| `e8b845e6b200328d0faef6e0f25ac600887af37e` | Measure reference latency and test two-stage motion metadata publication in r113 | 2, 3, 4, 5, 6 |
| `6ba23f3289147408e563356ddcc249ee33e8aa93` | Test bounded deadline diversions and trace following reference stalls in r112 | 2, 3, 4, 5, 6 |
| `2b887f55742e3b19c062534aa072e5a4be274a8e` | Qualify corrected CABAC bypass and rolling CPU ceilings on the r111 lab title | 2, 3, 4, 5, 6 |
| `017d048198a6c02793204829a0fe7dd0ff44b6a9` | Checkpoint r104 independent discovery and assignment with four physical controls | 2, 3, 4, 5, 6 |
| `f6bd8fd931c92170278011819394cc3f3b651bdf` | Record r102 live deployment | 2, 3, 4, 5, 6 |
| `3f3680fab23de810a1719509c5117db44bd943ab` | Record r100 live deployment | 2, 3, 4, 5, 6 |
| `92f9d021a81bc17e4085cf54facfe0ece006c3cf` | Record initial r95 live stream qualification | 2, 3, 4, 5, 6 |
| `1ddf63ff7f79b71ccb05040c121a6fcac03ce784` | Time all 180 hybrid pictures in PTS order on Ani3DS test title r83 | 2, 3, 4, 5, 6 |
| `0cd49a364bd1b86ffc2f5dee829736e816fb3c59` | Seal r147 negative authoritative precommit guard and retained qualified rollbacks | 3 |
| `13f7f41a7ada7d71eef69685cbd9c1151c5beaa0` | r147: conservatively gate compact assignment on current authoritative metadata | 3 |
| `6ec3950adcd35ee29f5cf424550f26b359e539cf` | r146: qualify compact projection opt-in under exact private HTTPS replay | 3, 4, 5, 6 |
| `b3c151e7e6c25e198b3966ea0a248f06b36aa978` | Seal physical r144 matched opt-in compact projection qualification | 3, 4, 5, 6 |
| `7e8a164c690a68d10e9910f773e3cb28b48aeee8` | r144: scoped matched stock/native-order projection playback and owner receipts | 3, 4, 5, 6 |
| `30c411de4189b63c1d457dffe63decfee0c20698` | Seal physical r143 real paired projection timing and exact equality | 3, 4, 5, 6 |
| `fd659ee225e924e62a85f68b4d882f31ea852a6e` | r143: measure stock and native-order compact projection on same owned metadata | 3, 4, 5, 6 |
| `664dbe500d1520754d08f696cb663501672ec45c` | Seal physical r141 long compact and indexed backward seek qualification | 3, 4, 5, 6 |
| `978faf9de0a186399b6076e3310f75238345062d` | Record r141 SD-side staging blocker and preserve exact QA rollback | 3, 4, 5, 6 |
| `c1754dd5c2bad506fee9532ef786681733d0fa8c` | r141: validate observed local TS keyframe before cold hybrid seek | 3, 4, 5, 6 |
| `e6023717bf83caa2b817a63c63b450319e15e991` | Record matched physical r132b early-priority screening and exact transport receipts | 3, 4, 5, 6 |
| `be001a573d93c655b2b51dd436481fb34a7761f8` | Scope r132b replay to exact hybrid playback controls and reject fallback | 3, 4, 5, 6 |
| `e3f7266a631dcf1a99ee3dc6914ad4f464c2d491` | r132b add bounded priority and owned TLS replay controls | 3, 4, 5, 6 |
| `432b88ff5f7374111b6f86afb7fbffc38f3e3cb5` | Record completed r132 physical contention and adaptive priority screening | 3, 4, 5, 6 |
| `3b85498aecf3ba7e12b5d1b1ae6fc3eb94f17b95` | Add matched r132 per-picture comparison analyzer | 3, 4, 5, 6 |
| `bf180bed5402cd78559011ec76c25c1376a8e1e3` | r132 instrument matched full-player network and RAM contention experiments | 3, 4, 5, 6 |
| `382130ea657718026ef05bc618781550658c9a7f` | r131f reuse media receiver rings and protect online hybrid heap | 3, 4, 5, 6 |
| `5ff5adccab0d5b123fbcba08b6e2a89753cefc54` | r131e buffer local startup and defer competing checkpoint writes | 3, 4, 5, 6 |
| `23fe24e06fcfa8c7e92493b09eb9b369e987bdfb` | r131d preserve local demux headroom and recover hybrid at last position | 3, 4, 5, 6 |
| `4eb183b0f11a8a8a6db0362649ee94a67fc5e33a` | Record r131c confirmed geometry overflow and demux memory evidence | 3, 4, 5, 6 |
| `89c2007121be291c303728a04245d1c4663f6da8` | r131c instrument geometry limits and add bounded overflow rendering | 3, 4, 5, 6 |
| `e2f1f543febe03abc888b02699354a0a04911253` | Preserve r131b physical failure and offline qualification analyzer | 3, 4, 5, 6 |
| `d6644f00aceab7f30d6295cd065329526fb09c63` | r131b observe actual heap extension failures and isolate past-cache budget | 3, 4, 5, 6 |
| `4e66e51e72b97e806ceea5b2c0988b4edf737e9e` | r131 share immutable padded packet backing across hybrid workers | 3, 4, 5, 6 |
| `512ca8eb6e016322198ccd41f2a4acbcd3dc6376` | r127: real-stream fixture capture and full-player input isolation | 3, 4, 5, 6 |
| `695b952cff41da7065c4bbf3bba8317f3cfbdffb` | Add bounded one-minute physical r126 screening suite | 3, 4, 5, 6 |
| `2adf9639a93cddc8a1666269f34587c0fcae334f` | Prepare prioritized r126 qualification and busy-network interference analysis | 3, 4, 5, 6 |
| `b1bfb2449379b0e5a6071fc5347bef4c6ccda296` | r126: independent socket readiness and TLS cipher preference experiments | 3, 4, 5, 6 |
| `99ed1c5494cace36a830392dbd7171a9a21c7254` | Checkpoint r124 TCP window trials and section metrics | 3, 4, 5, 6 |
| `609361220c1b3db6f18bcef50f7da13609bbdcd1` | r125: record planner allocation failures and heap state in diagnostic build | 3, 4, 5, 6 |
| `19af03e08c69b4b335cbdbc4cbf2a08b3c1fd41c` | Preserve inherited r123 evidence and r124 tuning plan | 3, 4, 5, 6 |
| `1d0d130962795718429e0abcf8efbeaf388eca17` | r124: coordinate demux admission with playable reserve watermarks | 3, 4, 5, 6 |
| `50aeffdf9de431974f6c1a452af97b8384e9ffda` | r123: configurable persistent HTTPS transport and initial watermark experiments | 3, 4, 5, 6 |
| `d2b4a978fd0fe9f64733ef59ca704e4c26233b6a` | r158: admit exact entropy for explicitly weighted P reference roots | 4, 5, 6 |
| `e6722bfa3e35faae1db83eff2b507806a2bcd493` | Document physical r157 trace and weighted P root rejection | 4, 5, 6 |
| `49353a111968c18cb94a82154645313ff8a783bc` | Record full r153 real episode and exact path nonactivation | 4, 5, 6 |
| `111c68516baf8744106eefef7e7d62b719d41eaf` | r157: require real-network receipt and guard diagnostic PTS conversion | 4, 5, 6 |
| `52386715dba9c03e1297de2db32c212b5f3c5e9b` | r156: targeted per-AU actual owner trace for deadline model calibration | 4, 5, 6 |
| `73d0c5d4dbf27cda967789d2fd6300009908e3b0` | r155: opt-in natural EOF owner receipt and redacted live analyzer | 4, 5, 6 |
| `1ec6239ef965f251750ca0aca55fd5fa22496e77` | r153 omit raw only for proven exact unsafe B owners | 4, 5, 6 |
| `8c9ecaaed3de5767042d29f2e83c39a4d9b42ae4` | Seal r152 capture-only physical gain and explicit projection coverage gap | 4, 5, 6 |
| `ebe8dc1a50f93b6faea31ce38576c47c7a15264f` | Record exact pinned r152 direct-motion oracle invocation | 4, 5, 6 |
| `84941658943ce62f9419655a88c8081adda8d3ea` | r152 reuse proven exact reference metadata for compact spatial projection | 4, 5, 6 |
| `0f4043c511c6e46c2325906b37ebe2859298266e` | r151 measure weighted service cost and guard exact closure before commitment | 4, 5, 6 |
| `ab32c5825ae67720a34a6d20b50bcc9454ae008f` | Preserve r150 SPS/PPS refusal and add homogeneous fixture admission oracle | 4, 5, 6 |
| `d6de74b807ac0605dfc5b89fffe319ca0a6257ca` | r150 optimize exact entropy and add long private HTTPS qualification | 4, 5, 6 |
| `c49772c24869925e5489e58e49c0e9866365043e` | r149 opt-in exact selective reference entropy and temporal direct recovery | 4, 5, 6 |
| `d450aff6b0a0d77ce2230ac1bfc0416d7557b2bf` | r148 private normal-player long-stream compact projection candidate | 4, 5, 6 |
| `7ef48edbb7c1cee98221e34881a380ff949af365` | Add shared-memory independent G1 transport for original r158 hybrid pipeline | 6 |
