#!/usr/bin/env node

/* eslint-env node */
const fs = require('fs');
const path = require('path');
const { execSync, spawnSync } = require('child_process');

/*
USAGE:
  node generate-changelog.cjs              # Generate changelog for today
  node generate-changelog.cjs --date=2026-05-20  # Generate for specific date
*/

class DynamicChangelogGenerator {
    constructor() {
        this.docsDir = path.join(process.cwd(), 'docs', 'changelog');
        this.categories = this.initializeCategories();

        const dateArg = process.argv.find(a => a.startsWith('--date='));
        this.targetDate = dateArg ? dateArg.split('=')[1] : new Date().toISOString().split('T')[0];
        console.log(`📅 Generating changelog for: ${this.targetDate}`);
    }

    initializeCategories() {
        return {
            '✨ Features': [],
            '🐞 Fixes': [],
            '🎨 UI/UX': [],
            '⚙️ Core': [],
            '🧪 Tests': [],
            '📖 Documentation': [],
            '⚙️ Others': []
        };
    }

    _shouldIgnore(filePath) {
        const f = filePath.toLowerCase();
        if (f.includes('.git/')) return true;
        if (f === 'generate-changelog.cjs' || f === 'git-push.cjs') return true;
        if (f.includes('docs/changelog/')) return true;
        if (f.endsWith('.dll') && !f.includes('src/')) return true;
        if (f.endsWith('.exe') && !f.includes('src/')) return true;
        if (f.endsWith('.o') || f.endsWith('.obj')) return true;
        if (f.endsWith('.pdb') || f.endsWith('.ilk')) return true;
        return false;
    }

    categorizeFile(filePath, diff, commitMessage) {
        const f = filePath.toLowerCase();
        const m = (commitMessage || '').toLowerCase();

        if (f.includes('.md') || f.includes('docs/') || f.includes('readme')) return '📖 Documentation';
        if (f.includes('test')) return '🧪 Tests';
        if (f.includes('/src/') && f.includes('dialog')) return '🎨 UI/UX';
        if (f.includes('/src/') && f.includes('ini_parser')) return '⚙️ Core';
        if (f.includes('/src/') && f.includes('result_writer')) return '⚙️ Core';
        if (f.includes('/src/') && f.includes('main')) return '⚙️ Core';
        if (f.includes('.rc') || f.includes('.def')) return '⚙️ Others';
        if (f.includes('build.bat')) return '⚙️ Others';
        if (m.includes('fix') || m.includes('bug')) return '🐞 Fixes';
        if (m.includes('feat') || m.includes('add')) return '✨ Features';

        return '⚙️ Others';
    }

    getCommitsSinceLastRun() {
        try {
            const commits = [];
            const today = this.targetDate;

            const gitResult = spawnSync('git', [
                'log',
                `--since=${today} 00:00:00`,
                `--until=${today} 23:59:59`,
                '--pretty=format:%H|%s|%ai',
                '--name-only'
            ], { encoding: 'utf8', cwd: process.cwd() });

            const output = gitResult.stdout || '';
            const lines = output.split('\n');
            let currentCommit = null;

            lines.forEach((line) => {
                if (line.includes('|')) {
                    if (currentCommit) commits.push(currentCommit);
                    const [hash, message, date] = line.split('|');
                    currentCommit = { hash: hash.trim(), message: message.trim(), date: date.trim(), files: [] };
                } else if (line.trim() && currentCommit) {
                    if (!this._shouldIgnore(line.trim())) {
                        currentCommit.files.push(line.trim());
                    }
                }
            });
            if (currentCommit) commits.push(currentCommit);

            try {
                const statusOutput = execSync('git status --porcelain', { encoding: 'utf8', cwd: process.cwd() });
                const changedFiles = statusOutput.split('\n')
                    .filter(line => line.trim())
                    .map(line => line.substring(3).trim())
                    .filter(f => !this._shouldIgnore(f));

                if (changedFiles.length > 0) {
                    commits.push({ hash: 'UNSTAGED', message: 'chore: unstaged changes', date: new Date().toISOString(), files: changedFiles });
                }
            } catch (e) { /* ignore */ }

            return commits;
        } catch (error) {
            console.warn('No commits found:', error.message);
            return [];
        }
    }

    getFileDiff(filePath, commitHash) {
        try {
            if (commitHash === 'UNSTAGED') {
                const result = spawnSync('git', ['diff', 'HEAD', '--', filePath], { encoding: 'utf8', cwd: process.cwd() });
                return result.stdout || '';
            } else {
                const result = spawnSync('git', ['show', commitHash, '--', filePath], { encoding: 'utf8', cwd: process.cwd() });
                return result.stdout || '';
            }
        } catch (error) { return ''; }
    }

    extractLineNumbers(diff) {
        const lineNumbers = [];
        const lines = diff.split('\n');
        let currentLine = 0;

        lines.forEach((line) => {
            if (line.startsWith('@@')) {
                const match = line.match(/@@ -\d+(?:,\d+)?\s+\+(\d+)/);
                if (match) currentLine = parseInt(match[1]);
            } else if (line.startsWith('+') && !line.startsWith('+++')) {
                if (!isNaN(currentLine) && currentLine > 0) { lineNumbers.push(currentLine); currentLine++; }
            } else if (!line.startsWith('-') || line.startsWith('---')) {
                if (!isNaN(currentLine) && currentLine > 0) currentLine++;
            }
        });

        if (lineNumbers.length === 0) return 'N/A';
        if (lineNumbers.length === 1) return `${lineNumbers[0]}`;
        const ranges = [];
        let start = lineNumbers[0], end = lineNumbers[0];
        for (let i = 1; i < lineNumbers.length; i++) {
            if (lineNumbers[i] === end + 1) { end = lineNumbers[i]; }
            else { ranges.push(start === end ? `${start}` : `${start}-${end}`); start = lineNumbers[i]; end = lineNumbers[i]; }
        }
        ranges.push(start === end ? `${start}` : `${start}-${end}`);
        return ranges.join(', ');
    }

    extractFunction(filePath, message, diff) {
        const fileName = path.basename(filePath || 'unknown', path.extname(filePath || ''));
        const f = (filePath || '').toLowerCase();

        const moduleMap = {
            'src/main': 'DLL entry point & exported functions',
            'src/ini_parser': 'INI config parser',
            'src/dialog': 'Custom Win32 file dialog',
            'src/result_writer': 'Result .status writer',
            'exports.def': 'DLL export definitions',
            'build.bat': 'Build script',
        };

        for (const [key, desc] of Object.entries(moduleMap)) {
            if (f.includes(key)) return desc;
        }

        if (message && message.includes(':')) {
            const afterColon = message.split(':').slice(1).join(':').trim();
            if (afterColon.length > 5 && afterColon.length < 100) return afterColon;
        }

        return `Module ${fileName}`;
    }

    extractChanges(filePath, diff) {
        const changes = new Set();
        const lines = (diff || '').split('\n');

        lines.forEach((line) => {
            const isAdd = line.startsWith('+') && !line.startsWith('+++');
            if (!isAdd) return;
            const c = line.substring(1).trim();

            if (c.match(/__declspec\(dllexport\)/)) changes.add('Tambah/ubah exported function');
            if (c.match(/CreateProcess/)) changes.add('Tambah process execution');
            if (c.match(/WaitForSingleObject/)) changes.add('Tambah wait for process');
            if (c.match(/WriteFile|CreateFile/)) changes.add('Tambah file I/O');
            if (c.match(/GetPrivateProfileString/)) changes.add('Tambah INI parsing');
            if (c.match(/ListView_/)) changes.add('Tambah/ubah ListView');
            if (c.match(/SetWindowSubclass/)) changes.add('Tambah window subclass');
            if (c.match(/WM_CONTEXTMENU|WM_RBUTTONDOWN/)) changes.add('Block context menu');
            if (c.match(/VK_DELETE|VK_F2/)) changes.add('Block destructive keys');
            if (c.match(/IFileDialog|CoCreateInstance/)) changes.add('Tambah IFileDialog COM');
            if (c.match(/SHCreateItemFromParsingName/)) changes.add('Tambah shell item');
            if (c.match(/WNetGetConnection/)) changes.add('Tambah UNC resolution');
        });

        const result = [...changes].map(s => s.trim()).filter(s => s.length > 3);
        return result.length > 0 ? result.join('; ') : 'Pembaruan kode';
    }

    formatTimestamp(date) {
        const d = new Date(date);
        return `${d.getFullYear()}${String(d.getMonth()+1).padStart(2,'0')}${String(d.getDate()).padStart(2,'0')}_${String(d.getHours()).padStart(2,'0')}${String(d.getMinutes()).padStart(2,'0')}${String(d.getSeconds()).padStart(2,'0')}`;
    }

    formatCodeDiff(diff) {
        if (!diff || diff.length < 10) return '// No significant code changes';
        const lines = diff.split('\n');
        const formattedLines = [];
        let lineCounter = 0, inDiffBlock = false, hasChanges = false;

        lines.forEach((line) => {
            if (line.startsWith('@@')) {
                const match = line.match(/@@ -\d+(?:,\d+)?\s+\+(\d+)/);
                if (match) { lineCounter = parseInt(match[1]); inDiffBlock = true; formattedLines.push(`// Line ${lineCounter}:`); }
            } else if (line.startsWith('+') && !line.startsWith('+++')) {
                if (inDiffBlock) { formattedLines.push(`+ ${line.substring(1)}`); lineCounter++; hasChanges = true; }
            } else if (line.startsWith('-') && !line.startsWith('---')) {
                if (inDiffBlock) { formattedLines.push(`- ${line.substring(1)}`); hasChanges = true; }
            } else if (line.startsWith(' ')) {
                if (inDiffBlock) lineCounter++;
            }
        });

        if (!hasChanges) return '// No significant changes detected';
        if (formattedLines.length > 50) formattedLines.splice(25, formattedLines.length - 50, '  // ... (truncated)');
        return formattedLines.join('\n');
    }

    generateChangelog() {
        const commits = this.getCommitsSinceLastRun();
        if (commits.length === 0) { console.log('No commits found'); return null; }

        const categories = this.initializeCategories();
        const processedFiles = new Set();

        commits.forEach(commit => {
            const timestamp = this.formatTimestamp(commit.date);
            commit.files.forEach(filePath => {
                if (this._shouldIgnore(filePath)) return;
                const fileKey = `${filePath}-${commit.hash}`;
                if (processedFiles.has(fileKey)) return;
                processedFiles.add(fileKey);

                const diff = this.getFileDiff(filePath, commit.hash);
                const category = this.categorizeFile(filePath, diff, commit.message);
                categories[category].push({
                    file: filePath, timestamp,
                    fungsi: this.extractFunction(filePath, commit.message, diff),
                    perubahan: this.extractChanges(filePath, diff),
                    lines: this.extractLineNumbers(diff),
                    diff: this.formatCodeDiff(diff), commit
                });
            });
        });

        return this.formatMarkdown(categories);
    }

    formatMarkdown(categories) {
        const today = new Date(this.targetDate + 'T12:00:00');
        const dateStr = today.toLocaleDateString('id-ID', { day: 'numeric', month: 'long', year: 'numeric' });
        let markdown = `# Code Changes Summary — SecureOpenDialogDLL\n\n## ${dateStr}\n\n`;
        let totalFiles = 0;
        const categoryCounts = {};

        Object.entries(categories).forEach(([category, entries]) => {
            if (entries.length === 0) return;
            totalFiles += entries.length;
            categoryCounts[category] = entries.length;
            markdown += `### ${category}\n\n`;
            entries.forEach((entry, index) => {
                markdown += `#### ${index + 1}. ${entry.file} [${entry.timestamp}]\n`;
                markdown += `**Fungsi:** ${entry.fungsi}  \n`;
                markdown += `**Perubahan:** ${entry.perubahan}  \n`;
                if (entry.lines !== 'N/A') markdown += `**Lines:** ${entry.lines}\n`;
                if (entry.diff && !entry.diff.includes('No significant')) {
                    markdown += '\n```c\n' + entry.diff + '\n```\n';
                }
                markdown += '\n---\n\n';
            });
        });

        markdown += '## 📊 **Summary**\n';
        Object.entries(categoryCounts).forEach(([cat, count]) => { markdown += `- **${cat}:** ${count} item${count > 1 ? 's' : ''}\n`; });
        markdown += `- **Total Files Modified:** ${totalFiles}\n`;
        const main = Object.entries(categoryCounts).sort(([,a],[,b]) => b - a)[0];
        if (main) markdown += `- **Main Focus:** ${main[0]}\n`;
        return markdown;
    }

    saveChangelog(content) {
        if (!fs.existsSync(this.docsDir)) fs.mkdirSync(this.docsDir, { recursive: true });
        const [year, month, day] = this.targetDate.split('-');
        const filepath = path.join(this.docsDir, `codeChange-${year}${month}${day}.md`);
        fs.writeFileSync(filepath, content);
        console.log(`Changelog saved to: ${filepath}`);
        return filepath;
    }

    run() {
        try {
            console.log('Generating changelog...');
            const changelog = this.generateChangelog();
            if (changelog) { this.saveChangelog(changelog); console.log('✅ Done!'); }
            else console.log('ℹ️ No changes to document');
        } catch (error) { console.error('❌ Error:', error.message); process.exit(1); }
    }
}

if (require.main === module) { new DynamicChangelogGenerator().run(); }
module.exports = DynamicChangelogGenerator;
