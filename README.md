# Branch for GitHub

面向 Windows 10 1703 及以上的非官方 GitHub 客户端。使用 C++/WinRT 创建原生 Windows.UI.Xaml 控件，界面为简体中文，跟随系统明暗主题。标题栏返回按钮与系统返回键共享导航历史。

## Fluent 自适应界面

应用启动时检测 UniversalApiContract v5。两套导航共享同一份页面历史和数据。

| 系统 | 导航 | 视觉效果 |
| --- | --- | --- |
| Windows 10 1703 (15063) | SplitView，820 有效像素以下为覆盖模式 | 经典主题控件 |
| Windows 10 1709 (16299) 及以上 | NavigationView，600 以下为最小模式，600 至 819 为紧凑模式，820 起展开 | 原生 Acrylic 工具栏与导航背景、Reveal 按钮和系统选择指示器 |

系统根据透明度设置、节电状态、窗口激活情况和硬件能力决定材质效果。正文使用不透明的系统页面背景。新控件与资源在确认 API 可用后才创建。参考 [NavigationView](https://learn.microsoft.com/en-us/uwp/api/windows.ui.xaml.controls.navigationview) 和 [Acrylic](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic)。

## 本地运行

已注册的开发版本可以直接从开始菜单打开 **Branch for GitHub**。开发注册引用解包目录，请勿在注册期间移动该目录。build.cmd 生成未签名 APPX，手机开发签名包另见下方。

从源码构建需要 Visual Studio 2022、MSVC v143、C++ UWP 库、带 C++/WinRT 头文件和 MakeAppx 的 Windows SDK。测试环境为 MSVC 14.40 和 SDK 10.0.22621.0。运行需要对应架构的 Microsoft.VCLibs.140.00 UWP 框架包。请先关闭正在运行的应用，再在项目目录执行以下命令。

```powershell
.\build.cmd x64
.\verify.ps1 x64
.\run.cmd x64
```

最后一条命令通过系统的 Add-AppxPackage -Register 注册本地开发包并启动，要求系统允许开发部署。没有安装证书或更改系统策略。也可用 Visual Studio 打开 Branch.vcxproj，选择 Release 和 x64 或 Win32 构建。该工程调用同一构建脚本，启动使用 run.cmd。切换编译器或 SDK 后用 `.\build.cmd x64 rebuild` 重建预编译头。

- 将三个命令的参数替换为 x86 即可构建、检查和注册 32 位版本。
- ARM32 用 `.\build.cmd arm` 构建，运行 `.\verify.ps1 arm` 校验。需要 MSVC ARM32 交叉编译工具、对应 UWP 库和 Windows SDK ARM 库。本机使用项目 build/arm-tools 下从 Visual Studio 17.10 清单提取并校验的 14.40.33807 工具。其他环境未提供本地工具时使用 VS 的 x64_arm 环境。
- Windows.Universal 的 MinVersion 为 10.0.15063.0，MaxVersionTested 为 10.0.16299.0，NTDDI_VERSION 为 Windows 10 RS2。使用较新 SDK 编译，发布前需在两个目标系统上分别测试和签名。

## Windows 10 Mobile

手机开发包位于 `build/arm/Branch-Mobile-ARM32.zip`，包含 Branch-arm.appx、BranchDev.cer 和微软签名的 Microsoft.VCLibs.arm.14.00.appx。仅面向允许开发部署并信任对应签名的设备。自签名证书默认不受信任，在设备上需按开发部署策略处理。已有同版本或更高版本的 ARM UWP 运行库时无需降级。请勿在 x64 桌面用 run.cmd 注册 ARM 包。

如需生成新的测试签名，在 PowerShell 7 下运行 `.\package-mobile.ps1`。每次都会创建新的临时密钥和证书，覆盖 Mobile 文件夹内的开发包及 ZIP，旧证书不能验证新包。脚本不更改系统证书信任。正式发布请使用自己的持续签名流程。

手机在 600 有效像素以下使用系统返回键，工具栏保留菜单、搜索和刷新，应用布局使用系统可见区域，横屏抽屉可以滚动。桌面以 BRANCH_TEST_RS2 和 BRANCH_TEST_PHONE 两个宏联合测试了 360×640 主页和导航。ARM32 已通过编译、包结构、签名数学验证和分块散列检查，未在手机上部署。

## 登录与账号管理

1.7.1 将登录方式分成两个独立页面。访客从“我的”或“通知”选择“设备授权登录”或“个人访问令牌登录”。已保存账号的访客可以直接选择“切换已保存的账号”。已登录时进入“账号管理 → 添加或重新授权账号”。两种登录方式都用 GitHub 的 `GET /user` 确认身份，再写入 Windows PasswordVault。默认连接 GitHub.com。企业登录使用所选服务器的身份验证接口。

### OAuth 设备授权

1. 在 [GitHub 开发者设置](https://github.com/settings/developers) 中创建或选择自己的 OAuth App，勾选 **Enable Device Flow**。注册页面要求填写的回调地址不参与设备授权。不要使用其他应用的 Client ID。
2. 进入“设备授权登录”，输入公开的 **Client ID**。点击“如何获取 Client ID？”可查看操作说明。请求授权码时自动保存到本机，下次登录可直接使用或选择“清除已保存的 Client ID”。无需 Client Secret，切勿将它输入应用。
3. 默认申请 `public_repo notifications read:org user:follow`。点击“更改权限”可以设置 Projects 的访问级别。仅在需要私有仓库访问时勾选完整 `repo` 权限，它将取代 `public_repo`。授权前请核对应用名称及权限。
4. 点击“获取授权码”，再点“打开验证页面”。在 [GitHub 设备验证页](https://github.com/login/device) 输入屏幕上的一次性代码，可在另一台设备上完成。不要分享这个代码。保持应用在授权页，验证后切回应用等待登录。离开页面会停止本地轮询，刷新会申请新代码。

应用按 GitHub 指定的间隔轮询，收到 slow_down 后延长间隔。拒绝或过期后可点“重新获取授权码”，返回登录设置会保留刚才选定的权限。参考 [GitHub Device Flow](https://docs.github.com/en/apps/oauth-apps/building-oauth-apps/authorizing-oauth-apps#device-flow)。

### PAT 与多账号

如果已有令牌，请选择“个人访问令牌登录”，核对站点后粘贴令牌并点击“登录”。没有令牌时可点击“在 GitHub 创建令牌”。请限制访问范围。部分功能受令牌类型、组织策略或账号权限限制。参考 [GitHub REST 身份验证](https://docs.github.com/en/rest/authentication/authenticating-to-the-rest-api)。

在“账号管理”选择已保存账号或访客，下次启动恢复上次选择。同一 GitHub 用户重新登录会更新凭据并重置该用户的缓存。移除账号会移除本地凭据并清理离线副本，撤销远端授权请使用 [GitHub 应用设置](https://github.com/settings/applications) 或令牌设置。

## 阅读与离线内容

README、Markdown 文件、议题、PR 和评论使用 [MD4C 0.5.2](https://github.com/mity/md4c/tree/release-0.5.2) 解析后交给原生 XAML 文本控件排版。支持标题、强调、引用、列表、任务项、分隔线、文本表格、代码块和 HTTPS 链接。可匹配的目录锚点在应用内跳转。图片以链接形式显示，不执行原始 HTML。解析量超过限制时回退到纯文本。MD4C 随包附带 MIT 许可证，本地对 UTF-16 字符串常量做了兼容修正。

代码文件和围栏代码块采用词法高亮，包括 C/C++、C#、Python、JavaScript、TypeScript、JSON、XML、SQL 等。Diff 按行着色。高对比度模式使用系统文字色。过长文件超出高亮预算的部分仍显示原文。

“主页”或“我的 → 离线阅读”可以查看最近保存的页面、开启仅离线模式和清除缓存。访客和各账号独立存储，按 Windows 当前用户加密，每个分区最多保留 40 个 API 响应，每条不超过 600,000 个 UTF-16 代码单元。评论可能单独占用条目。缓存只覆盖曾经打开的内容，不预下载整个仓库，也不保存头像。网络连接失败时尝试读取本地副本并标明时间。服务器返回权限错误时不会以旧内容覆盖错误。离线模式不排队提交任何更改，重新联网后请先刷新。

## 1.7 项目、仓库和部署

### GitHub Projects

- 从主页、用户或组织页、仓库页进入 Projects。使用 OAuth 时可在登录页选择不申请项目权限、只读 `read:project` 或读写 `project`。默认不增加权限，已有账号可在“账号管理”重新授权。PAT 需要目标项目和相关仓库的访问权限。参见 [GitHub Projects API](https://docs.github.com/en/issues/planning-and-tracking-with-projects/automating-your-project/using-the-api-to-manage-projects)。
- 可创建项目、打开表格或看板、添加已有 Issue 和 PR、创建草稿项、移除条目。移除项目草稿会删除该草稿。按项目权限显示字段编辑入口，可修改状态、单选、多选、迭代、日期、数字及文本，也可以清空字段。
- 表格和看板是本机视图，每页 20 项，横向滑动浏览。看板优先使用 Status 或“状态”，其次使用第一个单选字段。不同页的卡片分别分组，字段最多读取 100 个。网站保存的筛选和排序请在浏览器查看。旧版 Enterprise 的字段支持取决于服务端架构。

### 仓库和文件

- 仓库页的 Fork 支持自定义仓库名、选择个人账号或输入目标组织、仅复制默认分支。GitHub 异步处理复制。可浏览 Fork 列表。Watch 可查看或更改所有活动、仅参与或收到提及、忽略三种通知偏好。
- 在代码目录新建文件，或从分支打开文件进行编辑和删除。填写已有目标分支与提交说明，核对路径后确认。修改和删除会读取目标分支的当前文件，检查 SHA 并随请求提交。提交成功进入变更详情。新建和编辑支持 250000 字节以内的 UTF-8 文本，混合换行符可能被统一。提交快照只读。
- 从提交历史进入提交详情，查看签名状态、作者、父提交、文件增删统计、文本差异和快照，支持提交评论与回应。每页 20 个变更文件，缺少 patch 的文件只列出统计。支持 `branch-github://github.com/microsoft/terminal/commits`、`/commit/<sha>` 和 `/releases`。
- 发布详情提供 Markdown 说明、表情回应、附件和源代码 ZIP。下载使用系统保存选择器，流式写入文件，仅向初始 API 请求附加访问令牌。下载未过期的 Actions 构建产物使用相同流程。

### 部署审批

从“GitHub Actions → 运行详情”查看待审批环境、等待时长及审查者。只有 GitHub 返回当前账号可审批时才显示批准和拒绝。操作按环境单独确认，可填写审批意见。提交前重新读取待审批列表和运行记录，核对环境、权限、提交 SHA 与运行尝试次数。需要登录、联网及相应部署权限。参见 [GitHub 工作流运行接口](https://docs.github.com/en/rest/actions/workflow-runs#review-pending-deployments-for-a-workflow-run)。

## 1.6 拉取请求、议题和批量通知

### 拉取请求与审查

1. 从仓库、分支列表或拉取请求列表进入“创建拉取请求”。选取同一仓库的源分支和目标分支。下拉列表显示前 100 个分支，也可以手动输入。比较页按 GitHub 返回的差异展示最多 300 个文件。填写标题和正文，可勾选草稿。提交前再次比较分支。
2. 从 PR 的“文件变更 → 选择代码行并评论”选择单行或多行。默认直接发送，勾选“暂存到审查”则由 GitHub 保存到当前账号的待提交审查。可去其他文件继续添加。分支更新后需检查原审查。
3. 在“继续或提交审查”查看暂存内容、仅评论、批准、要求修改或放弃整份审查。放弃会删除服务器上当前账号的整份待提交审查，也包括从其他客户端暂存的评论。另有“审查会话”和“文件查看进度”，可查看回复、解决或重新打开会话、切换文件已查看状态。
4. 在开放的 PR 中可请求用户或团队审查、切换草稿状态、选择合并方式。合并会检查最新 PR 状态并传递源提交 SHA，最终以服务器规则为准。删除已合并源分支是单独的确认操作，客户端先检查保护状态、默认分支和最新 SHA。
5. 部分功能使用 GraphQL，需要有相应权限的登录账号和支持这些字段的服务端。参见 [GitHub 审查接口](https://docs.github.com/en/rest/pulls/reviews)。

### 议题与编辑器

- 时间线按页展示评论、变更记录、关联提交和交叉引用。子议题页可创建、关联和移除关联。新建和关联是两次请求，关联失败会告知已创建的编号，可以直接重新关联。参见 [GitHub 子议题接口](https://docs.github.com/en/rest/issues/sub-issues)。
- 新建议题时可选空白、Markdown 模板或仓库下的 `.github/ISSUE_TEMPLATE` YAML 表单。支持说明、单行、多行、单选、多选和必填校验，生成 Markdown 后再检查发布。默认标签和负责人取决于权限。超出 100000 字节、含 YAML 别名、复杂度超过限制或使用未识别字段的表单请走网页。YAML 解析使用 [LibYAML 0.2.5](https://github.com/yaml/libyaml/tree/0.2.5)，随包附 MIT 许可。
- 在 PR、Issue、讨论和评论编辑器中可预览 Markdown，输入 @ 或 @前缀后点击“@ 补全”。正文和标题停止输入约 450 毫秒后保存本机加密草稿，重新打开同一编辑入口可选择恢复。表单在生成正文后进入编辑器。引用回复会将原文作为 Markdown 引用。
- “通知 → 批量处理”只列出当前页符合筛选的通知，支持全选、标为已读、完成、保存到本机和取消订阅并忽略。确认后逐条执行，失败项单独提示。已保存通知为本机加密快照，不同步 GitHub Saved。清空离线页面不影响草稿和已保存通知，移除账号会一并删除。

## 1.5 企业服务器、讨论和链接

- 在“我的 → 使用 GitHub Enterprise 登录”输入受信任的 HTTPS 域名。已登录时先进入“账号管理 → 添加或重新授权账号”。支持标准端口的 Enterprise Server 和形如 `company.ghe.com` 的 Enterprise Cloud。需要设备信任站点证书，内网部署需允许应用访问专用网络。Server 使用 `/api/v3` 和 `/api/graphql`，Cloud 使用 `api.company.ghe.com`。不同服务器分开保存 Client ID，企业账号以“用户名@域名”区分凭据、离线缓存和通知偏好。OAuth App 须在目标站点配置并启用设备流，也可用该站点的 PAT。服务器版本、管理员策略与令牌权限会影响可用功能。
- 在已启用 Discussions 的仓库打开“讨论”。登录并联网后可以切换分类、发起讨论、分页阅读正文和评论、回复评论，并在具有权限时标记或撤销答案。访客可用浏览器打开。通知支持按讨论类型筛选。接口参见 [GitHub Discussions GraphQL](https://docs.github.com/en/graphql/guides/using-the-graphql-api-for-discussions)。
- 系统协议示例为 `branch-github://github.com/microsoft/terminal/discussions`。支持用户、仓库、通知、Issue、PR、讨论、Actions 运行、文件与目录。在“搜索 → 打开 GitHub 链接”也可以粘贴普通 HTTPS 地址。仅处理当前站点，链接不会切换账号或执行写入。文件链接按单段分支名解析，不支持百分号编码的路径。应用不接管浏览器的 github.com 网址。

## 1.4 议题、PR 和表情回应

- 仓库中的议题和 PR 列表可以切换开放与关闭状态，按关键词、标签、负责人、里程碑或 GitHub 搜索条件筛选。再次筛选时，已有条件会显示在关键词框里，可直接编辑。
- 在仓库或议题列表中新建议题。打开议题后可以修改标题、正文、标签、负责人和里程碑。每行一个标签，负责人用逗号分隔。里程碑使用仓库里的编号，详情页有查看入口。清空某个已填字段并保存即可移除对应设置。编辑时只发送改动的字段。GitHub 可能忽略无权修改的管理字段，请检查保存后的结果。
- 议题可以锁定和解锁讨论、关闭、标为不计划处理或重新打开。普通评论和行内评论支持编辑、删除自己的内容。
- 进入“拉取请求 → 文件变更 → 选择代码行并评论”。按新旧文件行号选择起始行。可选择同一段、同一侧的结束行，多行评论必须由前至后。仅可选 GitHub 返回的文本差异行。删除行对应旧文件，新增与上下文行对应新文件。发布前再次比较 PR 头部提交 SHA。代码行评论页支持回复讨论。
- 议题、PR、普通评论和行内评论可添加或撤回八种表情回应。撤回前按类型查找当前账号的回应。

## GitHub Actions

在仓库的“GitHub Actions”或 PR 的“Actions 检查”打开运行列表。可按工作流或状态查看运行记录，进入作业查看步骤、结果和日志。作业日志在线读取前 512 KiB，不写入页面缓存。GitHub 返回临时日志地址时使用不带令牌的独立 HTTPS 请求。

有相应权限的账号可取消运行，重跑全部、失败或单个作业。手动运行要求工作流声明 `workflow_dispatch`，填写分支或标签及可选的 JSON 输入对象。按钮可见不代表 GitHub 一定允许操作，实际权限由仓库与令牌决定。参考 [GitHub 工作流运行接口](https://docs.github.com/en/rest/actions/workflow-runs) 和 [工作流接口](https://docs.github.com/en/rest/actions/workflows)。

## 通知和后台同步

登录后打开“通知 → 筛选与同步”。可筛选未读、全部、参与情况、指定仓库、提及、审查请求、指派或通知类型。按原因及类型筛选时，每次最多向后检查五页，每页 20 条。支持单条已读、完成、忽略讨论。批量已读按钮明确标注所有仓库或当前仓库，在原因和参与筛选下隐藏。

“立即同步未读”会刷新未读列表的本地副本，最多 100 条。默认关闭后台同步。开启后应用通过 Windows 进程内 TimeTrigger 申请每 15 分钟运行一次，需联网，实际运行由 Windows 调度，可能受省电模式或后台权限限制。只有上次开启同步的账号处于当前登录状态时才会同步，访客或仅离线模式下暂停。其他账号启用后接替原账号，移除该账号会注销任务。可在同一入口关闭或查看最近同步状态。同步不会标记已读。

“动态磁贴与角标”和“Toast 通知”按账号独立开启，默认关闭。将应用固定到开始屏幕并选中中等磁贴即可查看未读数量。Toast 在首次同步时建立基准，之后按最近 100 条未读通知的编号和更新时间比较变化，合并显示数量，点击打开对应账号的通知页。较旧的通知重新进入这 100 条时也可能触发提醒。切换账号会清除之前显示的通知、磁贴内容和角标。提醒来自手动或后台同步，无法保证实时送达。

## 功能与权限

访客可浏览热门仓库、按语言探索、搜索仓库和用户、阅读议题和 PR、浏览分支与文件、查看提交列表与发布列表。提交和发布版本可在应用内打开详情。README、正文和差异显示为可选择的文本。文件预览限制为 250,000 字节。

- 主页提供分配给我的议题、我的 PR、等待审查、个人仓库和星标列表。登录后可以搜索代码、关注用户和管理星标。
- PR 提供文件差异、审查记录、代码行评论、批准、要求修改和合并。
- 在 PR 文件变更中打开可编辑文本文件，确认分支及提交说明后直接提交到来源分支。写入需要相应仓库权限。编辑器会统一换行符，混合换行的文件需谨慎处理。
- 与 [GitHub Mobile](https://docs.github.com/en/get-started/using-github/github-mobile) 仍有差距。尚无服务端实时推送、官方两步验证及设备审批、Copilot Chat 和完整仓库离线同步。

## 验证范围

`.\test.cmd` 运行设备授权状态转换、Markdown、代码高亮、议题字段、差异行号与多行范围、通知筛选、仓库路径、企业端点及深层链接测试。安装 graphql-core 后可运行 `python tests/check_discussions.py schema.graphql`，使用 [Octokit 公开架构](https://github.com/octokit/graphql-schema) 校验讨论、审查、PR 管理、模板和 Projects 共 28 个 GraphQL 操作。自动测试还包含 YAML 表单解析和异常输入限制、文件路径、下载文件名、提交链接和部署运行重试检查。1.7 在桌面访客模式验证了公开仓库的发布详情、提交差异和文件操作入口。项目读写、下载保存、Fork、Watch、部署审批及文件提交待实测。桌面端已验证协议冷启动打开仓库、运行中跳转讨论访客页和企业登录入口。1.6 已在 x64 访客环境验证公开时间线、交叉引用、PR 链接识别和文件差异。企业实例登录、讨论读写、磁贴与 Toast 实际送达仍待联调。已在 x64 界面检查双登录入口、公开仓库 README、强制离线回读、PR 差异和 Actions 运行详情、作业与步骤。真实 OAuth 授权、PAT、跨账号切换、写入操作、登录后日志下载、后台任务调度及手机真机部署需另行验证。

在较新 Windows 10 桌面系统上验证了 Fluent 深浅色、展开与折叠及页面切换。编译时定义 BRANCH_TEST_LIGHT 可以单独测试应用浅色，BRANCH_TEST_RS2 可以强制进入经典导航。常规构建不定义这两个宏。模拟分支不能代替 1703 和 1709 真机测试。

已用 x64 桌面开发注册验证启动、侧栏跳转、按语言搜索、公开仓库及空正文议题详情。x86 仅验证构建和包结构。verify.ps1 检查包内资源、目标系统声明、PE 架构和 AppContainer 标志，不会执行远程写入。

发布前还需在 15063 的宽屏及窄屏设备测试返回键、主题、输入法和网络断开恢复。在有权限的测试仓库中验证登录、通知、评论、PR 审查及文件保存。验证并发编辑时旧 SHA 的提交会被拒绝，退出登录后重启应恢复访客状态。
