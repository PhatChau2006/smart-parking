// All business workflows are in flows.json. These hooks secure Dashboard HTTP/Socket.IO.
const flows = require('./flows.json');
const flow = flows.find(node => node.type === 'tab' && node.id === 'core');
for (const { name, value, type } of flow?.env || []) {
  if (type === 'str' && (name.startsWith('MQTT_') || name === 'NODE_RED_CREDENTIAL_SECRET' || name === 'IOT_FIX_PORT')) {
    process.env[name] ??= value;
  }
}
process.env.TZ = 'Asia/Ho_Chi_Minh';
const runtime = { root: __dirname, env: process.env, fetch, Buffer, AbortSignal };
const verifySession = request => Promise.resolve().then(() => runtime.supabase.verifySession(request));
module.exports = {
  uiPort: Number(process.env.IOT_FIX_PORT || 1887),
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
  flowFile: 'flows.json',
  credentialSecret: process.env.NODE_RED_CREDENTIAL_SECRET,
  contextStorage: { default: { module: 'memory' }, disk: { module: 'localfilesystem' } },
  functionGlobalContext: {
    iotFixRuntime: runtime,
    supabase: { authenticate: (...a) => runtime.supabase.authenticate(...a), createSession: (...a) => runtime.supabase.createSession(...a), logout: (...a) => runtime.supabase.logout(...a), writeEvent: (...a) => runtime.supabase.writeEvent(...a), history: (...a) => runtime.supabase.history(...a), dayHistory: (...a) => runtime.supabase.dayHistory(...a) },
    verifySession, emailAlarm: { observe: (...a) => runtime.email.observe(...a), deliver: (...a) => runtime.email.deliver(...a) },
    fs: require('fs'), path: require('path'), crypto: require('crypto'),
    mailer: require('nodemailer'), projectRoot: runtime.root
  },
  functionExternalModules: false,
  editorTheme: { projects: { enabled: false } }
};
