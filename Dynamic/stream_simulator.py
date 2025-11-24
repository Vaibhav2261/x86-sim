import pandas as pd
import numpy as np
import time
from datetime import datetime
from models.model1_baseline import baseline_linear_price
from models.model2_demand_price import demand_based_price
from models.model3_competitor import competitive_price

def stream_simulation(csv_path, callback, delay=0.1, max_records=None):
    print("Starting Real-Time Streaming Simulation...")

    # Load and preprocess the data
    df = pd.read_csv(csv_path)
    df['Timestamp'] = pd.to_datetime(df['LastUpdatedDate'] + ' ' + df['LastUpdatedTime'], dayfirst=True)
    df = df.sort_values('Timestamp')

    # Setup
    lot_ids = df['ID'].unique()
    prev_prices = {lot: 10.0 for lot in lot_ids}
    lots_df = df[['ID', 'Latitude', 'Longitude', 'Capacity']].drop_duplicates('ID')
    print(f"Processing {len(df)} records across {len(lot_ids)} parking lots")
    print(f"Time range: {df['Timestamp'].min()} to {df['Timestamp'].max()}")

    processed = 0  # Counter to limit the number of records processed

    # Simulate real-time stream by grouped timestamps
    for ts, group in df.groupby('Timestamp'):
        output = []

        for _, row in group.iterrows():
            if max_records is not None and processed >= max_records:
                print("Max records reached, stopping simulation.")
                return

            lot_id = row['ID']

            # Run all three pricing models
            price1 = baseline_linear_price(prev_prices[lot_id], row['Occupancy'], row['Capacity'])

            price2 = demand_based_price(
                base_price=10.0,
                occupancy=row['Occupancy'],
                capacity=row['Capacity'],
                queue_length=row['QueueLength'],
                traffic=row['TrafficConditionNearby'],
                is_special_day=row['IsSpecialDay'],
                vehicle_type=row['VehicleType']
            )

            price3, reroute = competitive_price(
                lot_id, lots_df, row, prev_prices, base_price=10.0
            )

            # Update price tracking
            prev_prices[lot_id] = price3

            # Store result for this lot
            output.append({
                'Timestamp': ts,
                'LotID': lot_id,
                'Price1': round(price1, 2),
                'Price2': round(price2, 2),
                'Price3': round(price3, 2),
                'Reroute': reroute,
                'Occupancy': row['Occupancy'],
                'Capacity': row['Capacity'],
                'QueueLength': row['QueueLength'],
                'TrafficLevel': row['TrafficConditionNearby'],
                'VehicleType': row['VehicleType']
            })

            processed += 1

        # Simulate real-time delay
        time.sleep(delay)

        # Send batch to callback
        callback(output)
        print(f"Processed timestamp: {ts.strftime('%Y-%m-%d %H:%M:%S')} - {len(output)} lots updated")

    print("Streaming simulation completed!")


def quick_stream_test(csv_path, max_records=100):
    def test_callback(batch):
        for record in batch:
            print(
                f"Lot {record['LotID']}: "
                f"Model1=${record['Price1']}, "
                f"Model2=${record['Price2']}, "
                f"Model3=${record['Price3']}, "
                f"Reroute={record['Reroute']}"
            )

    print("Running Quick Stream Test...")
    stream_simulation(csv_path, test_callback, delay=0.01, max_records=max_records)


if __name__ == "__main__":
    quick_stream_test('D:/git/Dynamic/dataset.csv', max_records=50)
