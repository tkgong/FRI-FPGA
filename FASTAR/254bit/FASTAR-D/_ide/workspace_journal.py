# 2026-04-11T17:57:06.857771100
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-D")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

vitis.dispose()

