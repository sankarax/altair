from pathlib import Path
import hashlib
import json

import numpy as np
import pandas as pd


ROOT = Path(__file__).resolve().parents[1]

SOURCE = ROOT / "data/raw/sr22_flight.csv"
OUTPUT = ROOT / "data/processed/sr22_flight.csv"
METADATA = ROOT / "data/processed/sr22_flight.json"

PARAMETERS = {
    "AltB": "baro_altitude_ft",
    "AltMSL": "msl_altitude_ft",
    "AltGPS": "gps_altitude_ft",
    "IAS": "ias_kt",
    "TAS": "tas_kt",
    "GndSpd": "ground_speed_kt",
    "VSpd": "vertical_speed_fpm",
    "Pitch": "pitch_deg",
    "Roll": "roll_deg",
    "HDG": "heading_deg",
    "TRK": "track_deg",
    "Latitude": "latitude_deg",
    "Longitude": "longitude_deg",
    "NormAc": "normal_acceleration_g",
    "LatAc": "lateral_acceleration_g",
    "OAT": "outside_temperature_c",
    "E1 RPM": "engine_rpm",
    "E1 OilT": "oil_temperature_f",
    "E1 FFlow": "fuel_flow_gph",
    "volt1": "bus_voltage_v",
}


def main():
    df = pd.read_csv(
        SOURCE,
        skiprows=2,
        skipinitialspace=True,
        index_col=False,
        low_memory=False,
    )

    df.columns = df.columns.str.strip()

    original_count = len(df)

    timestamps = pd.to_datetime(
        df["Lcl Date"].astype(str).str.strip()
        + " "
        + df["Lcl Time"].astype(str).str.strip()
        + " "
        + df["UTCOfst"].astype(str).str.strip(),
        errors="coerce",
        utc=True,
    )

    processed = pd.DataFrame({
        "timestamp": timestamps
    })

    for source_name, output_name in PARAMETERS.items():
        if source_name not in df.columns:
            raise ValueError(
                f"Missing required column: {source_name}"
            )

        processed[output_name] = pd.to_numeric(
            df[source_name],
            errors="coerce",
        )

    processed.replace(
        [np.inf, -np.inf],
        np.nan,
        inplace=True,
    )

    invalid_timestamps = int(
        processed["timestamp"].isna().sum()
    )

    processed = processed.dropna(
        subset=["timestamp"]
    )

    processed = processed.sort_values(
        "timestamp",
        kind="stable",
    )

    duplicate_count = int(
        processed["timestamp"].duplicated().sum()
    )

    processed = processed.drop_duplicates(
        subset=["timestamp"],
        keep="last",
    ).reset_index(drop=True)

    if processed.empty:
        raise ValueError("No usable flight records")

    start_time = processed["timestamp"].iloc[0]
    end_time = processed["timestamp"].iloc[-1]

    elapsed_ms = (
        (processed["timestamp"] - start_time)
        .dt.total_seconds()
        .mul(1000)
        .round()
        .astype("int64")
    )

    processed.insert(0, "time_ms", elapsed_ms)
    processed = processed.drop(columns=["timestamp"])

    intervals = processed["time_ms"].diff().dropna()

    if not (intervals > 0).all():
        raise ValueError("Non-increasing replay timestamps")

    OUTPUT.parent.mkdir(
        parents=True,
        exist_ok=True,
    )

    processed.to_csv(
        OUTPUT,
        index=False,
        na_rep="nan",
        float_format="%.8f",
    )

    source_hash = hashlib.sha256(
        SOURCE.read_bytes()
    ).hexdigest()

    output_hash = hashlib.sha256(
        OUTPUT.read_bytes()
    ).hexdigest()

    metadata = {
        "dataset": "Cirrus SR22 Turbo flight recording",
        "aircraft": "Cirrus SR22 Turbo",
        "route": "Santa Monica to Santa Maria",
        "recording_date": "2026-03-11",
        "source_repository": (
            "https://github.com/captainkw/captain-dataset"
        ),
        "source_file": SOURCE.name,
        "source_sha256": source_hash,
        "processed_sha256": output_hash,
        "start_utc": start_time.isoformat(),
        "end_utc": end_time.isoformat(),
        "duration_ms": int(processed["time_ms"].iloc[-1]),
        "original_records": original_count,
        "processed_records": len(processed),
        "invalid_timestamps_removed": invalid_timestamps,
        "duplicate_timestamps_removed": duplicate_count,
        "missing_values": {
            column: int(processed[column].isna().sum())
            for column in processed.columns
        },
        "columns": list(processed.columns),
        "interpolation": "none",
        "replay_policy": "zero-order hold",
    }

    METADATA.write_text(
        json.dumps(metadata, indent=4) + "\n",
        encoding="utf-8",
    )

    print("ALTAIR flight preprocessing")
    print("=" * 60)

    print(f"Original records: {original_count}")
    print(f"Processed records: {len(processed)}")
    print(f"Invalid timestamps removed: {invalid_timestamps}")
    print(f"Duplicate timestamps removed: {duplicate_count}")

    print(
        f"Duration: "
        f"{metadata['duration_ms'] / 1000:.1f} seconds"
    )

    print(f"Minimum interval: {intervals.min():.0f} ms")
    print(f"Maximum interval: {intervals.max():.0f} ms")

    print(f"CSV: {OUTPUT.relative_to(ROOT)}")
    print(f"Metadata: {METADATA.relative_to(ROOT)}")

    print("\nPreprocessing complete")


if __name__ == "__main__":
    main()