const path = require('node:path');
const fs = require('node:fs');
const crypto = require('node:crypto');
const flowFile = path.join(__dirname, 'flow.json');
require('dotenv').config({ path: path.join(__dirname, '.env') });

// Existing V3 uses tab variables. A shared checkout uses .env instead.
const tab = JSON.parse(fs.readFileSync(flowFile, 'utf8')).find(node => node.type === 'tab' && node.id === 'core');
for (const { name, type, value } of tab?.env || []) {
  if (type === 'str') process.env[name] ??= value;
}
process.env.TZ = 'Asia/Ho_Chi_Minh';

function createSessions({ env, fetchImpl, now = Date.now }) {
  const locks = new Map();
  const sessions = new Map();
  const duration = 8 * 3600000;
  async function request(route, { method = 'GET', body, token } = {}) {
    const url = (env.SUPABASE_URL || '').replace(/\/$/, '');
    const key = env.SUPABASE_PUBLISHABLE_KEY || env.SUPABASE_ANON_KEY;
    if (!/^https:\/\//.test(url) || !key) throw new Error('Supabase chưa được cấu hình.');
    const headers = { apikey: key, 'Content-Type': 'application/json' };
    if (token) headers.Authorization = 'Bearer ' + token;
    const response = await fetchImpl(url + route, {
      method, headers, redirect: 'error',
      body: body === undefined ? undefined : JSON.stringify(body),
      signal: AbortSignal.timeout(15000)
    });
    if (!response.ok) throw Object.assign(new Error('Supabase Auth request failed'), { status: response.status });
    return response.json();
  }
  function save(id, record) {
    sessions.set(id, record);
  }
  function load(id) {
    const record = sessions.get(id);
    if (!record) throw Object.assign(new Error('Authentication required'), { status: 401 });
    return record;
  }
  function cookieId(req) {
    const value = (req.headers?.cookie || '').split(';').map(s => s.trim()).find(s => s.startsWith('parking_session='))?.slice(16);
    if (!value || !/^[a-f0-9]{64}$/.test(value)) throw Object.assign(new Error('Authentication required'), { status: 401 });
    return value;
  }
  async function withSession(id, work) {
    const previous = locks.get(id) || Promise.resolve();
    const task = previous.catch(() => {}).then(work);
    locks.set(id, task);
    try { return await task; } finally { if (locks.get(id) === task) locks.delete(id); }
  }
  function createSession(result) {
    if (!result.access_token || !result.refresh_token || !result.user?.id) throw new Error('No authenticated session');
    const currentTime = now();
    for (const [sessionId, record] of sessions) {
      if (record.expires <= currentTime && !locks.has(sessionId)) sessions.delete(sessionId);
    }
    const id = crypto.randomBytes(32).toString('hex');
    save(id, { access: result.access_token, refresh: result.refresh_token, uid: result.user.id, expires: now() + duration, tokenExpires: now() + (result.expires_in || 3600) * 1000 });
    return { id, maxAge: duration / 1000 };
  }
  async function verifySession(req) {
    const id = cookieId(req);
    return withSession(id, async () => {
      const record = load(id);
      if (record.expires <= now()) {
        sessions.delete(id);
        throw Object.assign(new Error('Authentication required'), { status: 401 });
      }
      if (record.tokenExpires <= now() + 60000) {
        try {
          const result = await request('/auth/v1/token?grant_type=refresh_token', { method: 'POST', body: { refresh_token: record.refresh } });
          record.access = result.access_token; record.refresh = result.refresh_token;
          record.tokenExpires = now() + result.expires_in * 1000;
          save(id, record);
        } catch (error) {
          if ([400, 401, 403].includes(error.status)) { sessions.delete(id); error.status = 401; }
          throw error;
        }
      }
      const user = await request('/auth/v1/user', { token: record.access });
      if (user.id !== record.uid) throw Object.assign(new Error('Authentication required'), { status: 401 });
      return { uid: user.id, email: user.email, exp: Math.floor(record.expires / 1000) };
    });
  }
  async function revokeSession(req) {
    let id;
    try { id = cookieId(req); } catch { return; }
    return withSession(id, async () => {
      let record;
      try { record = load(id); } catch { return; }
      sessions.delete(id);
      return record.access;
    });
  }
  return { createSession, verifySession, revokeSession };
}


const supabase = createSessions({ env: process.env, fetchImpl: fetch });
const verifySession = supabase.verifySession;

module.exports = {
  uiPort: Number(process.env.SMART_PARKING_PORT || 1888),
  httpAdminRoot: '/editor',
  httpAdminMiddleware(request, response, next) {
    if (['127.0.0.1', '::1', '::ffff:127.0.0.1'].includes(request.socket.remoteAddress)) return next();
    response.status(403).send('Editor chỉ được truy cập từ laptop chạy Node-RED.');
  },
  dashboard: {
    middleware(request, response, next) {
      verifySession(request).then(() => next()).catch(() => response.redirect('/auth/login'));
    },
    ioMiddleware(socket, next) {
      verifySession(socket.request).then(user => {
        const timer = setTimeout(() => socket.disconnect(true), Math.max(1, user.exp * 1000 - Date.now()));
        socket.on('disconnect', () => clearTimeout(timer));
        socket.use((packet, accept) => {
          verifySession(socket.request).then(() => accept()).catch(() => {
            accept(new Error('Session expired'));
            socket.disconnect(true);
          });
        });
        next();
      }).catch(() => next(new Error('Authentication required')));
    }
  },
  flowFile,
  credentialSecret: process.env.NODE_RED_CREDENTIAL_SECRET,
  contextStorage: { default: { module: 'memory' }, disk: { module: 'localfilesystem' } },
  functionGlobalContext: {
    supabase, verifySession, fs, path, crypto,
    projectRoot: fs.existsSync(path.join(__dirname, '.node-red-v3')) ? path.join(__dirname, '.node-red-v3') : __dirname
  },
  functionExternalModules: false,
  editorTheme: { projects: { enabled: false } }
};
