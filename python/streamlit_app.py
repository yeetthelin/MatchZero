import pathlib
import pandas as pd
import streamlit as st
import streamlit.components.v1 as components
import plotly.express as px

st.set_page_config(page_title="MatchZero Dashboard", layout="wide")

import time

ROOT = pathlib.Path.cwd()
TRADES_CSV = ROOT / "trades.csv"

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

if not TRADES_CSV.exists():
    st.warning(f"No trades.csv found at {TRADES_CSV}. Run a driver/backtest first.")
    st.stop()

df = pd.read_csv(TRADES_CSV)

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
st.dataframe(df.tail(200))

if "price" in df.columns:
    st.subheader("Price over time")
    if "timestamp" in df.columns:
        try:
            df["_ts"] = pd.to_datetime(df["timestamp"]) 
        except Exception:
            df["_ts"] = pd.to_datetime(df["timestamp"], unit="s", errors="coerce")
        fig = px.scatter(df, x="_ts", y="price", size=volume_col if volume_col else None, hover_data=df.columns)
    else:
        fig = px.line(df.reset_index(), x="index", y="price")
    st.plotly_chart(fig, width='stretch')

# Show last modified and allow manual refresh
try:
    mtime = TRADES_CSV.stat().st_mtime
    from datetime import datetime
    st.sidebar.write("trades.csv last modified:")
    st.sidebar.write(datetime.fromtimestamp(mtime).isoformat())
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

# Auto-refresh (client-side)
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
    refresh_ms = int(interval) * 1000
    components.html(
        f"""
        <script>
          setTimeout(() => {{
            window.parent.location.reload();
          }}, {refresh_ms});
        </script>
        """,
        height=0,
    )

st.write("Download trades CSV:")
with open(TRADES_CSV, "rb") as fh:
    st.download_button("Download trades.csv", fh, file_name="trades.csv")
