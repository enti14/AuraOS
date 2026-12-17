"""Recreate the Aura TLS root set from the OS trust store, by SHA-256 pin.
Never add unrelated certificates or use an insecure fallback. Removed roots
are omitted rather than reintroducing a certificate distrusted by the OS."""
from pathlib import Path
import hashlib, re, ssl, sys
root=Path(__file__).resolve().parents[1]
pins="""96bcec06264976f37460779acf28c5a7cfe8a3c0aae11a8ffcee05c0bddf08c6
69729b8e15a86efc177a57afb7171dfc64add28c2fca8cf1507e34453ccb1470
d947432abde7b7fa90fc2e6b59101b1280e0e1c7e4e40fa3c6887fff57a7f4cf
8d25cd97229dbf70356bda4eb3cc734031e24cf00fafcfd32dc76eb5841c7ea8
34d8a73ee208d9bcdb0d956520934b4e40e69482596e8b6f73c8426b010a6f48
349dfa4058c5e263123b398ae795573c4e1313c83fe68f93556cd5e8031b3c7d
4348a0e9444c78cb265e058d5e8944b4d84f9662bd26db257f8934a443c70161
cb3ccbb76031e5e0138f8dd39a23f9de47ffc35e43c1144cea27d46a5ab1cb5f
31ad6648f8104138c738f39ea4320133393e3a18cc02296ef97c2ac9ef6731d0
8ecde6884f3d87b1125ba31ac3fcb13d7016de7f57cc904fe1cb97c6ae98196e
1ba5b2aa8c65401a82960118f80bec4f62304d83cec4713a19c39c011ea46db4
18ce6cfe7bf14e60b2e347b8dfe868cb31d02ebb3ada271569f50343b46db3a4
e35d28419ed02025cfa69038cd623962458da5c695fbdea3c22b0bfb25897092
ebd41040e4bb3ec742c9e381d31ef2a41a48b6685c96e7cef3c1df6cd4331c99
cbb522d7b7f127ad6a0113865bdf1cd4102e7d0759af635a7cf4720dc963c53b
2cabeafe37d06ca22aba7391c0033d25982952c453647349763a3ab5ad6ccf69
e793c9b02fd8aa13e21c31228accb08119643b749c898964b1746d46c3d4cbd2
4ff460d54b9c86dabfbcfc5712e0400d2bed3fbc4d4fbdaa86e06adcd2a9ad7a
7bb647a62aeeac88bf257aa522d01ffea395e0ab45c73f93f65654ec38f25a06
c90f26f0fb1b4018b22227519b5ca2b53e2ca5b3be5cf18efe1bef47380c5383""".split()
bundle=Path(sys.argv[1] if len(sys.argv)>1 else '/etc/ssl/certs/ca-certificates.crt')
certs=re.findall(r'-----BEGIN CERTIFICATE-----.*?-----END CERTIFICATE-----',bundle.read_text(),re.S)
by_hash={hashlib.sha256(ssl.PEM_cert_to_DER_cert(c)).hexdigest():c for c in certs}
selected=[by_hash[p] for p in pins if p in by_hash]
missing=[p for p in pins if p not in by_hash]
if missing:
    print('Warning: omitting '+str(len(missing))+' original roots absent from OS trust store')
if len(selected)<10:
    raise SystemExit('Too few matching Aura root certificates; check the OS trust store')
(root/'src/roots.h').write_text('#pragma once\nstatic const char ROOTS[] PROGMEM = R"CERTS(\n'+'\n'.join(selected)+'\n)CERTS";\n')
print(f'Generated {len(selected)} pinned TLS root certificates')
