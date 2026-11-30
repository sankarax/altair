from pathlib import Path

import pandas as pd


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "data/raw/sr22_flight.csv"

PARAMETERS = [
    "AltB",
    "AltMSL",
    "AltGPS",
    "IAS",
    "TAS",
    "GndSpd",
    "VSpd",
    "Pitch",
    "Roll",
    "HDG",
    "TRK",
    "Latitude",
    "Longitude",
    "NormAc",
    "LatAc",
    "OAT",
    "E1 RPM",
    "E1 OilT",
    "E1 FFlow",
    "volt1",
]

df = pd.read_csv(
    SOURCE,
    skiprows=2,
    skipinitialspace=True,
    index_col=False,
    low_memory=False,
)

df.columns = df.columns.str.strip()

timestamps = pd.to_datetime(
    df["Lcl Date"].astype(str).str.strip()
    + " "
    + df["Lcl Time"].astype(str).str.strip()
    + " "
    + df["UTCOfst"].astype(str).str.strip(),
    errors="coerce",
    utc=True,
)

print("ALTAIR flight dataset inspection")
print("=" * 70)

print(f"Source: {SOURCE.name}")
print(f"Records: {len(df)}")
print(f"Columns: {len(df.columns)}")
print(f"Invalid timestamps: {timestamps.isna().sum()}")

valid_times = timestamps.dropna()

if valid_times.empty:
    raise ValueError("No valid timestamps found")

print(f"Start: {valid_times.min()}")
print(f"End: {valid_times.max()}")

duration = (
    valid_times.max() - valid_times.min()
).total_seconds()

print(f"Duration: {duration:.1f} seconds")
print(f"Duration: {duration / 60:.2f} minutes")

intervals = timestamps.diff().dt.total_seconds()

print("\nSampling intervals")
print("-" * 70)
print(f"Minimum: {intervals.min():.3f} s")
print(f"Median: {intervals.median():.3f} s")
print(f"Maximum: {intervals.max():.3f} s")
print(f"Duplicate timestamps: {(intervals == 0).sum()}")
print(f"Backward timestamps: {(intervals < 0).sum()}")

print("\nInterval distribution")
print(intervals.value_counts().head(10).to_string())

print("\nParameter statistics")
print("-" * 70)

print(
    f"{'Parameter':<16}"
    f"{'Valid':>8}"
    f"{'Missing':>10}"
    f"{'Minimum':>12}"
    f"{'Maximum':>12}"
    f"{'Mean':>12}"
)

for name in PARAMETERS:
    if name not in df.columns:
        print(f"{name:<16} Not available")
        continue

    values = pd.to_numeric(df[name], errors="coerce")

    print(
        f"{name:<16}"
        f"{values.notna().sum():>8}"
        f"{values.isna().sum():>10}"
        f"{values.min():>12.3f}"
        f"{values.max():>12.3f}"
        f"{values.mean():>12.3f}"
    )

required = [
    "AltB",
    "IAS",
    "Pitch",
    "Roll",
    "HDG",
    "Latitude",
    "Longitude",
]

measurements = df[required].apply(
    pd.to_numeric,
    errors="coerce",
)

complete = (
    measurements.notna().all(axis=1)
    & timestamps.notna()
)

print("\nComplete avionics records")
print("-" * 70)
print(f"Complete records: {complete.sum()}")
print(f" incomplete records: {(~complete).sum()}")

if complete.any():
    print(f"First complete record: {timestamps[complete].iloc[0]}")
    print(f"Last complete record: {timestamps[complete].iloc[-1]}")

print("\nInspection complete")