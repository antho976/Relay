# ue_data_table: Data Tables as text. export returns the table as CSV or JSON; import fills the
# table from text the agent wrote, then saves it.
lib = unreal.DataTableFunctionLibrary
table = load(ARGS["path"], "Data Table")
fmt = ARGS.get("format", "csv")
if ARGS["action"] == "export":
    text = lib.export_data_table_to_csv_string(table) if fmt == "csv" else lib.export_data_table_to_json_string(table)
    emit({"path": ARGS["path"], "format": fmt, "rows": len(lib.get_data_table_row_names(table)), "text": text})
elif ARGS["action"] == "import":
    # The engine fills what it knows and drops the rest of the file without failing, and what was in
    # the table is gone by then.
    import csv
    import io

    def plain(name):
        return re.sub(r"[^a-z0-9]", "", re.sub(r"^b(?=[A-Z])", "", str(name)).lower())

    has = next(csv.reader(io.StringIO(lib.export_data_table_to_csv_string(table))), [])[1:]
    if fmt == "csv":
        rows = [r for r in csv.reader(io.StringIO(ARGS["text"])) if r]
        given = [c for c in (rows[0][1:] if rows else []) if c.strip()]
    else:
        try:
            rows = json.loads(ARGS["text"])
        except ValueError as e:
            raise RuntimeError("the file is not JSON: %s. Nothing was changed" % e) from None
        rows = rows if isinstance(rows, list) else [rows]
        given = list(dict.fromkeys(k for r in rows if isinstance(r, dict) for k in r if k != "Name"))
    known = {plain(c) for c in has}
    strange = [c for c in given if plain(c) not in known]
    if has and strange:
        raise RuntimeError("the table has no column %s, so what is in it would be lost. Its columns: %s. Nothing was changed" % (", ".join(strange), ", ".join(has)))
    with unreal.ScopedEditorTransaction("Relay: fill data table"):
        ok = lib.fill_data_table_from_csv_string(table, ARGS["text"]) if fmt == "csv" else lib.fill_data_table_from_json_string(table, ARGS["text"])
    if not ok:
        raise RuntimeError("the engine rejected the %s; read the log (ue_log filter LogDataTable) for the row and column" % fmt)
    saved = save_asset(table)
    result = {"path": ARGS["path"], "rows": len(lib.get_data_table_row_names(table)), "saved": saved}
    left = [c for c in has if plain(c) not in {plain(g) for g in given}]
    if left:
        result["defaults"] = "not in the file, so every row has the default: %s" % ", ".join(left)
    if not saved:
        result["note"] = "the table is filled in the open editor but did not save (read-only or checked-out file?); save it there"
    emit(result)
else:
    raise RuntimeError("action must be export or import")
