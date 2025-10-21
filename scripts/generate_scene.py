import os
import json
import laspy
import numpy as np

def make_scene_from_folder(folder, output="generated_scene.json", scale=0.1):
    files = [f for f in os.listdir(folder) if f.lower().endswith((".las", ".laz"))]
    bounds = []

    # Pass 1: collect bounds
    for filename in files:
        with laspy.open(os.path.join(folder, filename)) as f:
            h = f.header
            bounds.append((np.array(h.mins), np.array(h.maxs)))

    # Compute global bbox (center of entire scene)
    all_mins = np.min([b[0] for b in bounds], axis=0)
    all_maxs = np.max([b[1] for b in bounds], axis=0)
    global_center = (all_mins + all_maxs) * 0.5

    # Rotation matrix Z-up → Y-up
    rot = np.array([
        [1,  0,  0],
        [0,  0,  1],
        [0, -1,  0]
    ])

    scene_objects = []
    for filename, (mins, maxs) in zip(files, bounds):
        file_path = os.path.abspath(os.path.join(folder, filename))

        # Center bbox to global origin
        bbox_points = np.array([
            mins - global_center,
            maxs - global_center
        ])

        # Rotate bbox (Z-up → Y-up)
        bbox_rot = bbox_points @ rot.T

        # Scale bbox
        bbox_scaled = bbox_rot * scale

        # Flatten to [minx, miny, minz, maxx, maxy, maxz]
        bbox_final = np.concatenate([
            np.min(bbox_scaled, axis=0),
            np.max(bbox_scaled, axis=0)
        ])

        # Compute tile center for TRS position
        tile_center = (mins + maxs) * 0.5
        rel_pos = tile_center - global_center
        rel_pos_rot = (rel_pos @ rot.T) * scale

        rotation = [0.7071, 0.7071, 0.0, 0.0]

        obj = {
            "type": "PointCloud",
            "path": file_path.replace("\\", "/"),
            "trs": {
                "position": rel_pos_rot.tolist(),
                "rotation": rotation,
                "scale": [scale, scale, scale]
            },
            "bbox": bbox_final.tolist()
        }
        scene_objects.append(obj)
        break

    with open(output, "w") as f:
        json.dump({"objects": scene_objects}, f, indent=4)

    print(f"✅ Scene written to {output}")
    print(f"  - Centered at 0,0,0")
    print(f"  - Rotated Z-up → Y-up")
    print(f"  - Scaled {scale}")

if __name__ == "__main__":
    make_scene_from_folder("D:/Projects/outpoint/assets/world")
