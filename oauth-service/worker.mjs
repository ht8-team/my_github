// Deploy as a module Worker on the project's trusted HTTPS origin.
// Only this service receives the OAuth app secret. Never log request bodies.
export async function exchange(request, env, send = fetch) {
  const fail = (status) => Response.json({error: "authorization_failed"}, {
    status, headers: {"Cache-Control":"no-store"}
  });
  const url = new URL(request.url);
  if (url.protocol !== "https:" || url.pathname !== "/exchange" || url.search) return fail(404);
  if (request.method !== "POST" || request.headers.get("content-type") !== "application/json" ||
      request.headers.has("origin")) return fail(400);
  if (!env.MYGH_CLIENT_ID || !env.MYGH_CLIENT_SECRET) return fail(503);
  try {
    const size = Number(request.headers.get("content-length"));
    if (!Number.isSafeInteger(size) || size < 1 || size > 2048) return fail(413);
    const input = await request.json();
    const {code, code_verifier, redirect_uri} = input;
    if (typeof code !== "string" || !/^[a-zA-Z0-9_.-]{1,256}$/.test(code) ||
        typeof code_verifier !== "string" || !/^[a-zA-Z0-9_-]{43}$/.test(code_verifier) ||
        typeof redirect_uri !== "string" || !/^http:\/\/127\.0\.0\.1:[1-9]\d{3,4}\/callback$/.test(redirect_uri) ||
        Number(new URL(redirect_uri).port) < 1024) return fail(400);
    const upstream = await send("https://github.com/login/oauth/access_token", {
      method: "POST", redirect: "error", signal: AbortSignal.timeout(12000),
      headers: {Accept: "application/json", "User-Agent": "MyGitHub-Login"},
      body: new URLSearchParams({client_id: env.MYGH_CLIENT_ID,
        client_secret: env.MYGH_CLIENT_SECRET, code, code_verifier, redirect_uri})
    });
    if (!upstream.ok) return fail(502);
    const data = await upstream.json();
    if (data.error || typeof data.access_token !== "string" || !data.access_token) return fail(400);
    return Response.json({access_token:data.access_token}, {headers:{"Cache-Control":"no-store"}});
  } catch {
    return fail(400);
  }
}
export default {fetch: (request, env) => exchange(request, env)};
