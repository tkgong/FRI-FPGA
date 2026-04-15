# 2026-04-11T19:23:35.756802400
import vitis

client = vitis.create_client()
client.set_workspace(path="FASTAR-M")

comp = client.get_component(name="hls_component")
comp.run(operation="SYNTHESIS")

comp.run(operation="SYNTHESIS")

vitis.dispose()

