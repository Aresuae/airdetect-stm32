const fs = require("fs");
const path = require("path");
const {
  Document,
  Packer,
  Paragraph,
  TextRun,
  HeadingLevel,
  ImageRun,
  Table,
  TableRow,
  TableCell,
  WidthType,
  AlignmentType,
  BorderStyle,
  ShadingType,
  PageBreak,
  Header,
  Footer,
  PageNumber,
  NumberFormat,
} = require("docx");

const IMG_DIR = path.join(__dirname, "images");
const OUT_FILE = path.join(__dirname, "..", "GitHub代码上传标准操作SOP.docx");

function img(name, width = 520, height = 320) {
  const file = path.join(IMG_DIR, name);
  if (!fs.existsSync(file)) {
    return new Paragraph({
      children: [new TextRun({ text: `[图片缺失: ${name}]`, color: "CC0000" })],
    });
  }
  return new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { before: 120, after: 120 },
    children: [
      new ImageRun({
        type: "png",
        data: fs.readFileSync(file),
        transformation: { width, height },
      }),
    ],
  });
}

function caption(text) {
  return new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { after: 240 },
    children: [new TextRun({ text, italics: true, size: 20, color: "666666" })],
  });
}

function p(text, opts = {}) {
  return new Paragraph({
    spacing: { after: 120, line: 360 },
    ...opts,
    children: [new TextRun({ text, size: 22, ...opts.run })],
  });
}

function bullet(text) {
  return new Paragraph({
    spacing: { after: 80, line: 360 },
    bullet: { level: 0 },
    children: [new TextRun({ text, size: 22 })],
  });
}

function numbered(text, ref) {
  return new Paragraph({
    spacing: { after: 80, line: 360 },
    numbering: { reference: ref, level: 0 },
    children: [new TextRun({ text, size: 22 })],
  });
}

function codeBlock(text) {
  const lines = text.split("\n");
  return lines.map(
    (line) =>
      new Paragraph({
        spacing: { after: 0, line: 280 },
        shading: { type: ShadingType.CLEAR, fill: "F5F5F5" },
        indent: { left: 360 },
        children: [
          new TextRun({
            text: line.length ? line : " ",
            font: "Consolas",
            size: 20,
          }),
        ],
      })
  );
}

function h1(text) {
  return new Paragraph({
    heading: HeadingLevel.HEADING_1,
    spacing: { before: 360, after: 200 },
    children: [new TextRun({ text, bold: true, size: 32 })],
  });
}

function h2(text) {
  return new Paragraph({
    heading: HeadingLevel.HEADING_2,
    spacing: { before: 280, after: 160 },
    children: [new TextRun({ text, bold: true, size: 28 })],
  });
}

function h3(text) {
  return new Paragraph({
    heading: HeadingLevel.HEADING_3,
    spacing: { before: 200, after: 120 },
    children: [new TextRun({ text, bold: true, size: 24 })],
  });
}

function table(rows) {
  return new Table({
    width: { size: 100, type: WidthType.PERCENTAGE },
    rows: rows.map((row, ri) =>
      new TableRow({
        children: row.map((cell, ci) =>
          new TableCell({
            borders: {
              top: { style: BorderStyle.SINGLE, size: 1 },
              bottom: { style: BorderStyle.SINGLE, size: 1 },
              left: { style: BorderStyle.SINGLE, size: 1 },
              right: { style: BorderStyle.SINGLE, size: 1 },
            },
            shading:
              ri === 0 ? { type: ShadingType.CLEAR, fill: "E8EEF7" } : undefined,
            children: [
              new Paragraph({
                children: [
                  new TextRun({
                    text: cell,
                    bold: ri === 0,
                    size: 20,
                  }),
                ],
              }),
            ],
          })
        ),
      })
    ),
  });
}

const numbering = {
  config: [
    {
      reference: "steps-main",
      levels: [{ level: 0, format: "decimal", text: "%1.", alignment: AlignmentType.START }],
    },
    {
      reference: "steps-sub",
      levels: [{ level: 0, format: "decimal", text: "%1.", alignment: AlignmentType.START }],
    },
    {
      reference: "steps-auth",
      levels: [{ level: 0, format: "decimal", text: "%1.", alignment: AlignmentType.START }],
    },
  ],
};

const children = [
  new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { after: 120 },
    children: [new TextRun({ text: "GitHub 代码上传标准操作 SOP", bold: true, size: 44 })],
  }),
  new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { after: 400 },
    children: [
      new TextRun({ text: "Standard Operating Procedure", size: 24, color: "666666" }),
    ],
  }),

  table([
    ["文档编号", "SOP-GITHUB-001"],
    ["版本", "V1.0"],
    ["编制日期", "2026-06-23"],
    ["适用对象", "需要将本地项目上传至 GitHub 的个人开发者 / 团队"],
    ["适用环境", "Windows 10/11 + Git + 浏览器 + GitHub 账号"],
  ]),

  h1("1. 文档目的"),
  p(
    "本 SOP 规范「本地已有代码项目 → 创建 GitHub 远程仓库 → 建立连接 → 首次推送 → 日常更新 → 多版本管理」的完整操作流程，确保任何人可按步骤独立完成代码上传，避免误选 GitHub 功能（如 Issue、Project）导致无法存放源码。"
  ),

  h1("2. 核心概念（必读）"),
  table([
    ["GitHub 功能", "用途", "上传代码时是否选择"],
    ["Repository（仓库）", "存放项目源码与版本历史", "✅ 必须选择"],
    ["Issue（议题）", "记录 Bug、任务、需求讨论", "❌ 不用于上传代码"],
    ["Project（项目看板）", "管理任务进度（Kanban）", "❌ 不用于上传代码"],
    ["Release（发布）", "为某个版本打标签并提供下载", "可选，用于多版本发布"],
  ]),
  p(
    "结论：上传自己的代码库，应创建 New repository（新建仓库），而不是 New issue 或 New project。"
  ),

  h1("3. 前置条件检查清单"),
  bullet("已注册 GitHub 账号（示例账号：Aresuae）并可正常登录 https://github.com"),
  bullet("本机已安装 Git（命令行执行 git --version 有版本号输出）"),
  bullet("本地项目目录可访问（示例：G:\\airdetect）"),
  bullet("网络可访问 GitHub（公司网络可能需要代理）"),
  bullet("已完成 Git 用户身份配置（首次使用需配置，见第 8 节）"),

  h1("4. 整体流程概览"),
  img("02-git-workflow-diagram.png", 560, 220),
  caption("图 1  Git 代码上传整体流程"),

  table([
    ["阶段", "操作位置", "关键命令/动作"],
    ["A. 创建远程仓库", "GitHub 网页", "New repository → Create repository"],
    ["B. 本地初始化", "PowerShell / Git Bash", "git init → git add → git commit"],
    ["C. 连接远程", "PowerShell / Git Bash", "git remote add origin <URL>"],
    ["D. 首次推送", "PowerShell / Git Bash", "git push -u origin main"],
    ["E. 日常更新", "PowerShell / Git Bash", "git add → git commit → git push"],
  ]),

  new Paragraph({ children: [new PageBreak()] }),

  h1("5. 标准操作步骤"),

  h2("5.1 在 GitHub 创建空仓库"),
  numbered("登录 GitHub，点击右上角「+」按钮。", "steps-main"),
  numbered("选择 New repository（新建仓库）。", "steps-main"),
  img("01-github-dashboard-new-menu.png", 520, 280),
  caption("图 2  GitHub 首页「+」菜单 — 选择 New repository"),

  numbered("填写仓库信息：", "steps-main"),
  bullet("Repository name：仓库名，如 airdetect"),
  bullet("Description：可选，项目简介"),
  bullet("Public / Private：公开或私有"),
  bullet("⚠️ 若本地已有代码：不要勾选 Add a README、.gitignore、License（避免首次推送冲突）"),
  img("03-create-repository-form.png", 520, 340),
  caption("图 3  创建仓库表单填写示意"),

  numbered("点击绿色按钮 Create repository。", "steps-main"),
  numbered("创建成功后进入 Quick Setup 页面，复制 HTTPS 地址，形如：", "steps-main"),
  ...codeBlock("https://github.com/Aresuae/airdetect.git"),
  img("04-quick-setup-remote-url.png", 520, 300),
  caption("图 4  Quick Setup 页面 — 复制远程仓库 URL 与推送命令"),

  h2("5.2 本地准备项目（以 STM32/Keil 项目为例）"),
  numbered("打开 PowerShell，进入项目根目录：", "steps-sub"),
  ...codeBlock("cd G:\\airdetect"),
  numbered("（推荐）创建 .gitignore，排除编译产物与 IDE 私有文件：", "steps-sub"),
  ...codeBlock(
    [
      "# Keil / ARM 编译产物",
      "Objects/",
      "Listings/",
      "*.uvguix.*",
      "*.uvoptx",
      "*.scvd",
      "*.crf",
      "*.d",
      "*.o",
      "*.axf",
      "*.hex",
      "*.map",
      "*.htm",
      "*.lnp",
      "*.dep",
      "*.iex",
      "",
      "# 系统文件",
      "Thumbs.db",
      "Desktop.ini",
    ].join("\n")
  ),
  numbered("初始化 Git 仓库：", "steps-sub"),
  ...codeBlock("git init -b main"),
  p("若 Git 版本较旧不支持 -b 参数，可使用：git init && git symbolic-ref HEAD refs/heads/main"),

  h2("5.3 首次提交（Commit）"),
  numbered("查看当前状态：", "steps-sub"),
  ...codeBlock("git status"),
  numbered("将所有需要上传的文件加入暂存区：", "steps-sub"),
  ...codeBlock("git add ."),
  numbered("创建首次提交：", "steps-sub"),
  ...codeBlock('git commit -m "Initial commit: project upload"'),
  p("说明：commit 是本地版本快照；此时代码尚未上传到 GitHub。"),

  h2("5.4 连接远程仓库（核心步骤）"),
  p("「连接代码库」= 告诉本地 Git：远程仓库的 URL 是什么。远程名称通常叫 origin。"),
  numbered("添加远程地址（将 URL 替换为你在 Quick Setup 页复制的地址）：", "steps-sub"),
  ...codeBlock("git remote add origin https://github.com/Aresuae/airdetect.git"),
  numbered("验证连接是否配置成功：", "steps-sub"),
  ...codeBlock("git remote -v"),
  p("期望输出示例："),
  ...codeBlock(
    [
      "origin  https://github.com/Aresuae/airdetect.git (fetch)",
      "origin  https://github.com/Aresuae/airdetect.git (push)",
    ].join("\n")
  ),
  p("若提示 fatal: remote origin already exists，说明已配置过。可用以下命令修改："),
  ...codeBlock("git remote set-url origin https://github.com/Aresuae/新仓库名.git"),

  h2("5.5 首次推送到 GitHub"),
  numbered("推送 main 分支并建立跟踪关系：", "steps-sub"),
  ...codeBlock("git push -u origin main"),
  numbered("浏览器刷新 GitHub 仓库页面，确认源码、README 等文件已出现。", "steps-sub"),
  p("✅ 至此，本地代码库与 GitHub 远程仓库已完成首次同步。"),

  new Paragraph({ children: [new PageBreak()] }),

  h1("6. 身份验证（推送时必遇）"),
  p("2021 年起 GitHub 已不支持账号密码推送，需使用 Personal Access Token（PAT）或 SSH Key。"),
  img("05-github-authentication.png", 560, 260),
  caption("图 5  两种常用认证方式对比"),

  h2("6.1 方式 A：HTTPS + Personal Access Token（推荐新手）"),
  numbered("GitHub → 右上角头像 → Settings → Developer settings → Personal access tokens。", "steps-auth"),
  numbered("Generate new token（classic 或 fine-grained 均可），勾选 repo 权限。", "steps-auth"),
  numbered("复制 Token（只显示一次，请妥善保存）。", "steps-auth"),
  numbered("执行 git push 时：", "steps-auth"),
  bullet("Username：你的 GitHub 用户名"),
  bullet("Password：粘贴 Token（不是登录密码）"),
  p("Windows 可启用 Git Credential Manager，首次输入后自动记住。"),

  h2("6.2 方式 B：SSH Key（推荐长期使用）"),
  numbered("生成密钥：", "steps-auth"),
  ...codeBlock('ssh-keygen -t ed25519 -C "your_email@example.com"'),
  numbered("复制公钥内容：", "steps-auth"),
  ...codeBlock("cat ~/.ssh/id_ed25519.pub"),
  numbered("GitHub → Settings → SSH and GPG keys → New SSH key → 粘贴公钥。", "steps-auth"),
  numbered("远程地址改用 SSH 格式：", "steps-auth"),
  ...codeBlock("git remote set-url origin git@github.com:Aresuae/airdetect.git"),

  h1("7. 日常更新 SOP（代码修改后）"),
  p("每次修改本地代码并需要同步到 GitHub 时，重复以下三步："),
  ...codeBlock(
    [
      "cd G:\\airdetect",
      "git status",
      "git add .",
      'git commit -m "描述本次修改内容"',
      "git push",
    ].join("\n")
  ),
  table([
    ["命令", "作用"],
    ["git status", "查看哪些文件被修改"],
    ["git add .", "暂存所有变更（也可 git add 指定文件）"],
    ['git commit -m "..."', "在本地创建一个新版本快照"],
    ["git push", "将本地 commit 上传到 GitHub"],
  ]),

  h1("8. 首次使用 Git 的用户配置"),
  ...codeBlock(
    [
      'git config --global user.name "你的姓名或昵称"',
      'git config --global user.email "你的GitHub邮箱"',
      "git config --global init.defaultBranch main",
    ].join("\n")
  ),
  p("只需配置一次，之后所有仓库生效。"),

  h1("9. 多版本管理 SOP"),
  p("若项目存在 v1.0、v2.0 等多个里程碑版本，推荐使用 Tag + Release，而不是创建多个仓库。"),
  img("06-version-management.png", 560, 240),
  caption("图 6  Tag / Branch / Release 三种版本管理方式"),

  h2("9.1 使用 Tag 标记版本（推荐）"),
  ...codeBlock(
    [
      "git tag -a v1.0 -m \"第一版：基础传感器显示\"",
      "git tag -a v2.0 -m \"第二版：WiFi 上云完整版\"",
      "git push origin --tags",
    ].join("\n")
  ),
  p("在 GitHub 仓库页 → Releases → Draft a new release → 选择 Tag，可附带 .hex 固件等文件。"),

  h2("9.2 使用 Branch 管理并行开发"),
  ...codeBlock(
    [
      "git checkout -b feature-wifi",
      "# ... 开发完成后 ...",
      "git push -u origin feature-wifi",
    ].join("\n")
  ),
  p("稳定版保留在 main 分支；实验功能在独立分支开发。"),

  h1("10. 常见问题与处理"),
  table([
    ["现象", "原因", "解决方法"],
    ["remote origin already exists", "重复添加远程", "git remote set-url origin <新URL>"],
    ["failed to push / rejected", "远程有本地没有的提交", "先 git pull --rebase origin main 再 push"],
    ["Authentication failed", "密码/token 错误", "使用 PAT 或配置 SSH"],
    ["推送了 Objects/ 等编译文件", "缺少 .gitignore", "添加 .gitignore 后 git rm -r --cached Objects/"],
    ["仓库太大推送失败", "含大二进制文件", "使用 Git LFS 或不上传编译产物"],
  ]),

  h1("11. 完整命令速查（本地已有项目 → 首次上传）"),
  ...codeBlock(
    [
      "cd G:\\airdetect",
      "git init -b main",
      "git add .",
      'git commit -m "Initial commit"',
      "git remote add origin https://github.com/Aresuae/airdetect.git",
      "git push -u origin main",
    ].join("\n")
  ),

  h1("12. 验收标准"),
  bullet("GitHub 仓库页面可看到完整项目文件结构"),
  bullet("git remote -v 显示正确的 origin URL"),
  bullet("git log 可看到提交历史"),
  bullet("后续 git push 可正常同步最新修改"),
  bullet("（可选）Releases 页存在对应版本 Tag"),

  new Paragraph({ spacing: { before: 400 } }),
  p("— 文档结束 —", { alignment: AlignmentType.CENTER, run: { color: "999999" } }),
  p("参考：GitHub 官方文档 https://docs.github.com", {
    alignment: AlignmentType.CENTER,
    run: { size: 18, color: "999999" },
  }),
];

const doc = new Document({
  numbering,
  sections: [
    {
      properties: {
        page: {
          margin: { top: 1440, right: 1440, bottom: 1440, left: 1440 },
        },
      },
      headers: {
        default: new Header({
          children: [
            new Paragraph({
              alignment: AlignmentType.RIGHT,
              children: [
                new TextRun({
                  text: "GitHub 代码上传 SOP  V1.0",
                  size: 18,
                  color: "888888",
                }),
              ],
            }),
          ],
        }),
      },
      footers: {
        default: new Footer({
          children: [
            new Paragraph({
              alignment: AlignmentType.CENTER,
              children: [
                new TextRun({ text: "第 ", size: 18 }),
                new TextRun({
                  children: [PageNumber.CURRENT],
                  size: 18,
                }),
                new TextRun({ text: " 页", size: 18 }),
              ],
            }),
          ],
        }),
      },
      children,
    },
  ],
});

Packer.toBuffer(doc).then((buffer) => {
  fs.writeFileSync(OUT_FILE, buffer);
  console.log("Generated:", OUT_FILE);
});
