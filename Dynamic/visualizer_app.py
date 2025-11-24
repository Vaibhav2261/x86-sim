from bokeh.plotting import curdoc
from visualization import RealTimeVisualizer  # adjust import path
from stream_simulator import stream_simulation  # your fixed streaming code
import pandas as pd

# Load dataset
df = pd.read_csv("D:\git\Dynamic\dataset.csv")
lot_ids = df['ID'].unique()[:5]  # limit to first 5 lots for visualization

# Create visualizer
visualizer = RealTimeVisualizer(lot_ids)

# Start streaming simulation
def callback(batch):
    visualizer.update(batch)

stream_simulation("dataset.csv", callback=callback, delay=0.1, max_records=100)

# Attach layout to Bokeh document
curdoc().add_root(visualizer.layout)
