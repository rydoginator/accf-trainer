// Start the local Python/SQLite backend without npm dependencies.
const {spawn} = require('node:child_process');
const path = require('node:path');
const python = process.env.PYTHON || (process.platform === 'win32' ? 'python' : 'python3');
const child = spawn(python, [ path.join(__dirname, 'server.py'), ...process.argv.slice(2) ],
                    {stdio : 'inherit', cwd : __dirname});
child.on('error', err => {
    console.error('Unable to start Python:', err.message);
    process.exitCode = 1;
});
child.on('exit', code => { process.exitCode = code || 0; });
for (const signal of ['SIGINT', 'SIGTERM'])
    process.on(signal, () => child.kill(signal));
