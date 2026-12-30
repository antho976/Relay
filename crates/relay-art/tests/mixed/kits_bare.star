# Robots and insects put into an asset, with nothing painted: their UVs are laid by the asset, for they have none.
a = Asset("SM_Hulk"); a.add(forge.robot("drone", tris=31000)); a.done()
b = Asset("SM_Beetle"); b.add(forge.insect("beetle")); b.done()
