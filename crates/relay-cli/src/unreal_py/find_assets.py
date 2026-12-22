# ue_assets find: by a fragment of the name, by class, under one or more folders.
query = str(ARGS.get("query") or "").lower()
classes = set(c.lower() for c in ARGS.get("class_names") or [])
limit = max(1, min(int(ARGS.get("limit") or 100), 5000))
found, more, seen_classes = [], 0, set()
for root in ARGS.get("package_paths") or ARGS.get("paths") or [ARGS.get("path") or "/Game"]:
    for data in assets_under(root):
        cls, name = class_name(data), str(data.asset_name)
        seen_classes.add(cls)
        if query not in name.lower() or (classes and cls.lower() not in classes):
            continue
        if len(found) >= limit:
            more += 1
            continue
        found.append([name, cls, str(data.package_name)])
out = {"count": len(found) + more, "columns": ["name", "class", "path"], "assets": found}
if more:
    out["left_out"] = "%d more; narrow query, class_names or path, or raise limit" % more
unknown = sorted(c for c in classes if c not in set(s.lower() for s in seen_classes))
if not found and unknown:
    out["note"] = "no asset there is of class %s; there are: %s" % (", ".join(unknown), ", ".join(sorted(seen_classes)))
emit(out)
