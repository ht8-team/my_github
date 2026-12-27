import test from "node:test";
import assert from "node:assert/strict";
import {exchange} from "../oauth-service/worker.mjs";
const env={MYGH_CLIENT_ID:"localfixture", MYGH_CLIENT_SECRET:"fixture-only"};
const fields={code:"abc123",code_verifier:"x".repeat(43),redirect_uri:"http://127.0.0.1:39871/callback"};
function request(input,extra={}) {
  const body=JSON.stringify(input);
  return new Request("https://login.example.test/exchange",{method:"POST",body,
    headers:{"content-type":"application/json","content-length":String(body.length),...extra}});
}
test("fixed upstream, server-owned credentials, no-store response",async()=>{
  let calls=0;
  const response=await exchange(request({...fields,client_id:"ignored"}),env,async(url,init)=>{
    calls++;
    assert.equal(url,"https://github.com/login/oauth/access_token");
    assert.equal(init.redirect,"error");
    assert.deepEqual(Object.fromEntries(init.body),{...fields,client_id:env.MYGH_CLIENT_ID,client_secret:env.MYGH_CLIENT_SECRET});
    return Response.json({access_token:"mock",unused:"ignored"});
  });
  assert.equal(calls,1);
  assert.equal(response.headers.get("cache-control"),"no-store");
  assert.deepEqual(await response.json(),{access_token:"mock"});
});
test("reject invalid requests before sending anything",async()=>{
  let calls=0;
  for(const bad of [{code_verifier:""},{redirect_uri:"https://elsewhere.test/"},{code:null}]) {
    const r=await exchange(request({...fields,...bad}),env,()=>{calls++});
    assert.equal(r.status,400);
  }
  assert.equal((await exchange(request(fields,{origin:"https://other.test"}),env,()=>{calls++})).status,400);
  assert.equal(calls,0);
  const r=await exchange(request(fields),env,async()=>Response.json({error:"denied",details:"sensitive"}));
  assert.deepEqual(await r.json(),{error:"authorization_failed"});
});
