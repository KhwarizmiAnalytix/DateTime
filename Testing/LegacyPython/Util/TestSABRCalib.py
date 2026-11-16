# import matplotlib.pyplot as plt
import numpy as np
from datetimemodules.Util import (
    zabrMixtureAnalytics,
)
from datetimemodules.util.numpy_support import numpy_to_datetime

forward = 0.02
expiry = 30

strikes_ = np.array([0.005, 0.01, 0.015, 0.02, 0.03, 0.04, 0.1])
vol_mkt = np.array(
    [
        0.004521604588484326,
        0.0045150515644656435,
        0.00453757172060262,
        0.0045929795759942025,
        0.004802213368506864,
        0.005118242807176879,
        0.0077189606938335995,
    ]
)

obj = zabrMixtureAnalytics(
    expiry, forward, 0.0132, 0.2, 1.25, 0.2, 0.0001, 0.197, -0.444
)

targets = numpy_to_datetime(vol_mkt)
strikes = numpy_to_datetime(strikes_)
obj.calibrate(targets, strikes, 200)
