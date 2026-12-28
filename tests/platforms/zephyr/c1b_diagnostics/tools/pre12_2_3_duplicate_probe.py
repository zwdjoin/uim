#!/usr/bin/env python3
"""Generate an isolated Zephyr 3.7 fragment regression probe from its upstream test."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser()
p.add_argument("zephyr", type=Path)
p.add_argument("output", type=Path)
a = p.parse_args()
src = a.zephyr / "tests/net/ieee802154/6lo_fragment"
out = a.output
(out / "src").mkdir(parents=True, exist_ok=False)
(out / "CMakeLists.txt").write_text((src / "CMakeLists.txt").read_text())
(out / "prj.conf").write_text((src / "prj.conf").read_text() +
                               "\nCONFIG_MINIMAL_LIBC=y\nCONFIG_IEEE802154_NRF5=n\n")
s = (src / "src/main.c").read_text()
needle = "static bool test_fragment(struct net_fragment_data *data)"
assert s.count(needle) == 1
s = s.replace(needle, "static bool duplicate_first;\n\n" + needle)
s = s.replace("int result = false;", "int result = false;\n\tbool injected = false;")
needle = """case NET_OK:
\t\t\tbuf = buf->frags;
\t\t\tbreak;"""
assert s.count(needle) == 1
s = s.replace(needle, """case NET_OK:
\t\t\trxpkt = NULL; /* consumed by reassembly */
\t\t\tif (duplicate_first && !injected) {
\t\t\t\tinjected = true;
\t\t\t\tprintk("PROBE duplicate FRAG1\\n");
\t\t\t} else {
\t\t\t\tbuf = buf->frags;
\t\t\t}
\t\t\tbreak;""")
needle = "\ncompare:\n"
assert s.count(needle) == 1
s = s.replace(needle, """
    if (!rxpkt) {
        printk("PROBE reassembly incomplete after all fragments\\n");
        goto end;
    }
compare:
""")
s = s[:s.index("ZTEST(ieee802154_6lo_fragment,")] + """
ZTEST(ieee802154_6lo_fragment, test_baseline)
{
    duplicate_first = false;
    zassert_true(test_fragment(&test_data_8));
}

ZTEST(ieee802154_6lo_fragment, test_duplicate_should_reassemble)
{
    duplicate_first = true;
    zassert_true(test_fragment(&test_data_8));
}
ZTEST_SUITE(ieee802154_6lo_fragment, NULL, NULL, NULL, NULL, NULL);
"""
(out / "src/main.c").write_text(s)
