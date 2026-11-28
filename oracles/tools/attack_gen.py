import sys; os_dir = sys.argv[1]
import os; os.makedirs(os_dir, exist_ok=True); os.chdir(os_dir)
import os

def w(n,s): open(n,'w').write(s)
# 1 classic billion laughs, 10 levels x10
s='<?xml version="1.0"?>\n<!DOCTYPE lolz [\n <!ENTITY lol "lol">\n'
s+=' <!ENTITY lol0 "&lol;&lol;&lol;&lol;&lol;&lol;&lol;&lol;&lol;&lol;">\n'
for i in range(1,10): s+=f' <!ENTITY lol{i} "'+f'&lol{i-1};'*10+'">\n'
s+=']>\n<lolz>&lol9;</lolz>\n'; w('bl_classic.xml',s)
# 2 param-entity laughs (PE chain used in an entity value)
s='<?xml version="1.0"?>\n<!DOCTYPE lolz [\n <!ENTITY % p0 "lol">\n'
for i in range(1,10): s+=f' <!ENTITY % p{i} "'+f'%p{i-1};'*10+'">\n'
s+=' <!ENTITY x "%p9;">\n]>\n<lolz>&x;</lolz>\n'; w('pe_laugh.xml',s)
# 2b PE laughs used at the top level of the DTD (expands to declarations)
s='<?xml version="1.0"?>\n<!DOCTYPE lolz [\n <!ENTITY % p0 "<!-- lol -->">\n'
for i in range(1,10): s+=f' <!ENTITY % p{i} "'+f'%p{i-1};'*10+'">\n'
s+=' %p9;\n]>\n<lolz/>\n'; w('pe_laugh_toplevel.xml',s)
# 3 quadratic blowup: 100KB entity x 10k refs
s='<?xml version="1.0"?>\n<!DOCTYPE r [\n <!ENTITY a "'+'a'*100000+'">\n]>\n<r>'+'&a;'*10000+'</r>\n'; w('quad_content.xml',s)
# 4 nested attribute variants
s='<?xml version="1.0"?>\n<!DOCTYPE r [\n <!ENTITY lol "lol">\n'
s+=' <!ENTITY lol0 "&lol;&lol;&lol;&lol;&lol;&lol;&lol;&lol;&lol;&lol;">\n'
for i in range(1,10): s+=f' <!ENTITY lol{i} "'+f'&lol{i-1};'*10+'">\n'
s+=']>\n<r a="&lol9;"/>\n'; w('bl_attr.xml',s)
s='<?xml version="1.0"?>\n<!DOCTYPE r [\n <!ENTITY a "'+'a'*100000+'">\n]>\n<r '+' '.join(f'a{i}="&a;&a;&a;&a;&a;&a;&a;&a;&a;&a;"' for i in range(1000))+'/>\n'; w('quad_attr.xml',s)  # 1000 attrs x 10 refs = 10k refs
# 4c: attribute with nested levels, 5 levels x 20 then 1 attr, 50 attributes (moderate)
s='<?xml version="1.0"?>\n<!DOCTYPE r [\n <!ENTITY e0 "xxxxxxxxxx">\n'
for i in range(1,6): s+=f' <!ENTITY e{i} "'+f'&e{i-1};'*20+'">\n'
s+=']>\n<r '+' '.join(f'a{i}="&e5;"' for i in range(50))+'/>\n'; w('nested_attr_many.xml',s)
# 5 benign-ish moderate expansion (should be accepted by C): 3 levels x 10 of "lol" = 3KB
s='<?xml version="1.0"?>\n<!DOCTYPE r [\n <!ENTITY l "lol">\n <!ENTITY l0 "'+'&l;'*10+'">\n <!ENTITY l1 "'+'&l0;'*10+'">\n <!ENTITY l2 "'+'&l1;'*10+'">\n]>\n<r>&l2;</r>\n'; w('benign_small_expansion.xml',s)
# 6 deep nesting of entity references (depth 2000) -> stack exhaustion probe
s='<?xml version="1.0"?>\n<!DOCTYPE r [\n <!ENTITY e0 "x">\n'
for i in range(1,3000): s+=f' <!ENTITY e{i} "&e{i-1};">\n'
s+=']>\n<r>&e2999;</r>\n'; w('deep_entity_chain.xml',s)

# ---- benign documents C accepts: heavy but legitimate entity use (shapes from the audit; sizes are approximate) ----
def doc(ents, body): return '<?xml version="1.0"?>\n<!DOCTYPE r [\n' + ents + ']>\n<r>' + body + '</r>\n'
s = doc(''.join(f' <!ENTITY e{i} "{"v"*40}{i}">\n' for i in range(200)), ''.join(f'<p>&e{i%200};&e{(i*7)%200};</p>\n' for i in range(30000))); w('benign_many_entities.xml', s)          # ~1.3MB out
s = doc(' <!ENTITY legal "' + 'copyright notice text. ' * 45 + '">\n', '<p>&legal;</p>' * 4000); w('benign_boilerplate.xml', s)                                  # ~4MB out
s = doc(' <!ENTITY e0 "' + 'x' * 100 + '">\n' + ''.join(f' <!ENTITY e{i} "' + f'&e{i-1};' * 10 + '">\n' for i in range(1, 4)), '&e3;' * 2); w('benign_nested_moderate.xml', s)  # ~2MB out
s = doc(' <!ENTITY e "' + 'x' * 1000 + '">\n', ''.join('<i a="' + '&e;' * 5 + '"/>' for _ in range(1500))); w('benign_attr_heavy.xml', s)                              # ~7.5MB out
s = doc(' <!ENTITY e "' + 'x' * 1000 + '">\n', '<p>&e;</p>' * 2000); w('benign_boundary_ok.xml', s)                                                                  # ~2MB out
s = doc(' <!ENTITY e "' + 'x' * 10000 + '">\n', '<p>&e;</p>' * 2000); w('boundary_big.xml', s)                                                                        # ~20MB out: C rejects (43)
s = doc(' <!ENTITY co "Example Corp text.">\n', ''.join('<a>' + 'plain text content line ' * 15 + ' &co; end</a>\n' for _ in range(140000))); w('benign_big56mb.xml', s)  # ~56MB, one entity
