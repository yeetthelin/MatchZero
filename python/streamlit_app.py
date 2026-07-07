import pathlib
import pandas as pd
import plotly.graph_objects as go
import streamlit as st
import plotly.express as px

st.set_page_config(page_title="MatchZero Dashboard", layout="wide")

import time

ROOT = pathlib.Path(__file__).resolve().parents[1]
TRADES_CSV = ROOT / "trades.csv"
SNAPSHOT_CANDIDATES = [
    ROOT / "snapshots.csv",
    ROOT / "snapshot.csv",
    ROOT / "book_snapshots.csv",
]

st.title("MatchZero — Order Book Observability")

def _read_query_params() -> dict[str, str]:
    try:
        params = dict(st.query_params)
        return {key: str(value) for key, value in params.items()}
    except Exception:
        params = st.experimental_get_query_params()
        return {key: values[0] if values else "" for key, values in params.items()}


def _write_query_params(params: dict[str, str]) -> None:
    try:
        st.query_params.clear()
        for key, value in params.items():
            st.query_params[key] = value
    except Exception:
        st.experimental_set_query_params(**params)


query_params = _read_query_params()
auto_refresh_default = query_params.get("auto_refresh", "0").lower() in {"1", "true", "yes", "on"}
refresh_interval_default = int(query_params.get("refresh_interval", "5") or 5)


def _time_column(frame: pd.DataFrame) -> str | None:
    for candidate in ("timestamp", "timestamp_ns", "time", "ts"):
        if candidate in frame.columns:
            return candidate
    return None


def _add_time_axis(frame: pd.DataFrame) -> pd.DataFrame:
    time_col = _time_column(frame)
    if time_col is None:
        frame = frame.copy()
        frame["_idx"] = range(len(frame))
        return frame

    frame = frame.copy()
    if time_col.endswith("_ns"):
        numeric = pd.to_numeric(frame[time_col], errors="coerce")
        # Support mixed datasets: older rows may use logical counters while newer
        # rows use true epoch nanoseconds.
        epoch_mask = numeric >= 1e15
        frame["_ts"] = pd.to_datetime(numeric.where(epoch_mask), unit="ns", errors="coerce")
        if (~epoch_mask).any():
            frame["_tick"] = numeric.where(~epoch_mask)
    else:
        try:
            frame["_ts"] = pd.to_datetime(frame[time_col])
        except Exception:
            frame["_ts"] = pd.to_datetime(frame[time_col], unit="s", errors="coerce")
    return frame


def _price_quantity_columns(frame: pd.DataFrame) -> tuple[str | None, str | None]:
    price_col = "price" if "price" in frame.columns else None
    qty_candidates = ("quantity", "qty", "size", "volume")
    qty_col = next((col for col in qty_candidates if col in frame.columns), None)
    return price_col, qty_col

if not TRADES_CSV.exists():
    st.warning(f"No trades.csv found at {TRADES_CSV}. Run a driver/backtest first.")
    st.stop()

df = pd.read_csv(TRADES_CSV)
df = _add_time_axis(df)

st.subheader("Summary")
total_trades = len(df)
volume_col = None
for c in ("size", "qty", "quantity", "volume"):
    if c in df.columns:
        volume_col = c
        break

total_volume = int(df[volume_col].sum()) if volume_col else None
vwap = None
if volume_col and "price" in df.columns:
    vwap = (df["price"] * df[volume_col]).sum() / df[volume_col].sum()

col1, col2, col3 = st.columns(3)
col1.metric("Total trades", total_trades)
col2.metric("Total volume", f"{total_volume}" if total_volume is not None else "N/A")
col3.metric("VWAP", f"{vwap:.6f}" if vwap is not None else "N/A")

st.subheader("Recent trades")
display_df = df.tail(200).copy()
if "timestamp_ns" in display_df.columns:
    display_df["timestamp_ns"] = display_df["timestamp_ns"].astype("Int64").astype(str)
st.dataframe(display_df)

price_col, qty_col = _price_quantity_columns(df)

if price_col:
    st.subheader("Price over time")
    if "_ts" in df.columns and df["_ts"].notna().any():
        fig = px.scatter(df, x="_ts", y=price_col, size=qty_col if qty_col else None, hover_data=df.columns)
    elif "_tick" in df.columns and df["_tick"].notna().any():
        fig = px.line(df, x="_tick", y=price_col)
        fig.update_layout(xaxis_title="logical timestamp (tick)")
    else:
        fig = px.line(df.reset_index(), x="index", y=price_col)
    st.plotly_chart(fig, width="stretch")

if price_col and qty_col:
    st.subheader("VWAP over time")
    cumulative_notional = (df[price_col] * df[qty_col]).cumsum()
    cumulative_volume = df[qty_col].cumsum().replace(0, pd.NA)
    vwap_series = cumulative_notional / cumulative_volume
    vwap_frame = df.copy()
    vwap_frame["vwap"] = vwap_series
    vwap_frame = vwap_frame.dropna(subset=["vwap"])
    if not vwap_frame.empty:
        if "_ts" in vwap_frame.columns and vwap_frame["_ts"].notna().any():
            vwap_fig = px.line(vwap_frame, x="_ts", y="vwap")
        elif "_tick" in vwap_frame.columns and vwap_frame["_tick"].notna().any():
            vwap_fig = px.line(vwap_frame, x="_tick", y="vwap")
            vwap_fig.update_layout(xaxis_title="logical timestamp (tick)")
        else:
            vwap_fig = px.line(vwap_frame.reset_index(), x="index", y="vwap")
        st.plotly_chart(vwap_fig, width="stretch")

snapshot_path = next((path for path in SNAPSHOT_CANDIDATES if path.exists()), None)
if snapshot_path is not None:
    snapshot_df = pd.read_csv(snapshot_path)
    depth_cols = [
        column
        for column in snapshot_df.columns
        if column.startswith("bid_depth_") or column.startswith("ask_depth_")
    ]
    if depth_cols:
        st.subheader("Book depth heatmap")
        heatmap_frame = snapshot_df[depth_cols].fillna(0.0)
        heatmap = go.Figure(
            data=go.Heatmap(
                z=heatmap_frame.to_numpy(),
                x=depth_cols,
                y=list(range(len(heatmap_frame))),
                colorscale="Viridis",
                colorbar=dict(title="Qty"),
            )
        )
        heatmap.update_layout(xaxis_title="Book level", yaxis_title="Snapshot index")
        st.plotly_chart(heatmap, width="stretch")
else:
    st.info("Depth snapshots were not found yet. If you generate `snapshots.csv`, the heatmap will appear here automatically.")

# Show last modified and allow manual refresh
try:
    mtime = TRADES_CSV.stat().st_mtime
    from datetime import datetime
    now = datetime.now().timestamp()
    age_sec = max(0.0, now - mtime)
    st.sidebar.write("trades.csv path:")
    st.sidebar.write(str(TRADES_CSV))
    st.sidebar.write("trades.csv last modified:")
    st.sidebar.write(datetime.fromtimestamp(mtime).isoformat())
    st.sidebar.write(f"rows: {len(df)}")
    if "timestamp_ns" in df.columns and not df.empty:
        st.sidebar.write(f"latest timestamp_ns: {df['timestamp_ns'].iloc[-1]}")
    if age_sec > 2 * int(refresh_interval_default):
        st.sidebar.warning(
            "No recent file updates detected. Start `python/live_feed.py` in another terminal for live updates."
        )
except Exception:
    pass

if st.sidebar.button("Refresh"):
    # streamlit removed/changed experimental_rerun in some versions.
    # Prefer calling it if available, else change query params to force a rerun.
    try:
        if hasattr(st, "experimental_rerun"):
            st.experimental_rerun()
        else:
            import time
            params = st.experimental_get_query_params()
            params["_r"] = int(time.time())
            st.experimental_set_query_params(**params)
    except Exception:
        # As a last resort, instruct the user to manually reload.
        st.sidebar.info("Please reload the page to refresh.")

# Auto-refresh (server-side rerun)
auto = st.sidebar.checkbox("Auto-refresh page", value=auto_refresh_default, key="auto_refresh_enabled")
interval = st.sidebar.number_input(
    "Refresh interval (seconds)",
    min_value=1,
    max_value=60,
    value=refresh_interval_default,
    key="auto_refresh_interval",
)

current_params = {
    "auto_refresh": "1" if auto else "0",
    "refresh_interval": str(int(interval)),
}
if query_params.get("auto_refresh") != current_params["auto_refresh"] or query_params.get("refresh_interval") != current_params["refresh_interval"]:
    _write_query_params(current_params)

if auto:
        time.sleep(int(interval))
        st.rerun()

st.write("Download trades CSV:")
with open(TRADES_CSV, "rb") as fh:
    st.download_button("Download trades.csv", fh, file_name="trades.csv")
