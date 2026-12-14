# AA 二创工程与外置自定义素材

在技能目录用 Python 3.10+ 运行。输入为原始 .aap 或 .aap2，输出目录必须尚不存在。

```powershell
python scripts/aa_bundle.py "D:/AA/data/projects/夏日.aap2" "D:/导出/夏日分享包"
python scripts/aa_bundle.py "D:/故事.aap" "D:/导出/故事分享包" --pack "D:/额外素材" --no-global
```

按优先级查找工程同名目录、ProjectName 目录、依次指定的 --pack 目录、projects 同级 overrides 和当前用户 AzureArchive/data/overrides。--no-global 跳过最后两处。额外包先解压，--pack 指向含 manifest.json 的目录。仅使用这些自定义目录，不搜官方基础库或其他磁盘。清单路径须在各自根目录内，拒绝网络地址、绝对路径、越界引用。对不可信工程优先使用 --no-global 并检查导出清单。

遍历各节点与分支，按名称、编号、背景哈希、台词 voice 与 LineId 对照清单。支持背景、角色、弹窗、音效、配音、背景效果和音乐。没有配音清单时也尝试 voices/资源键.扩展名。按原字节复制并去重，保留原剧情。无法从名称推断的数字 BGM 需在额外包 BgmOverrides 条目提供与 bgmId 一致的 Id。Spine 尝试附带同名前缀的骨骼、图集与贴图，优先用可用的小立绘替代。多页图集、动态骨骼和专用效果不保证完整还原。

输出中的 Fanmade/夏日.aap2 与 Fanmade/夏日/resources.json、media/ 一同交付。播放器点右上角向上箭头，选「导入文件夹」，选择 Fanmade。依赖官方资源时另行导入共享 Resources。不要只发送工程文件。

检查输出根目录 report.json。files 为复制的唯一文件数，missing 为清单有声明但未找到文件的键，unmatched 为未命中自定义包的引用（可含官方资源、备用 LineId），warnings 为兼容提醒。退出码 2 且有报告表示部分文件缺失，保留已导出内容并告知用户，补齐后换新目录重跑。没有报告时检查命令错误。分发前核对未匹配条目和素材授权，不自动上传。
