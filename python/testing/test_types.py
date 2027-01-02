import pytest

import f3d


@pytest.mark.parametrize(
    "make_value, values",
    [
        (lambda v: f3d.Color(*v), [1.0, 0.5, 0.25]),
        (lambda v: f3d.Direction(*v), [1.0, 0.5, 0.25]),
        (f3d.Transform2D, [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]),
    ],
    ids=["color", "direction", "transform2d"],
)
def test_compare(make_value, values):
    value = make_value(values)
    assert value.compare(make_value(values), 0.0)

    for component in range(len(values)):
        other = values.copy()
        other[component] += 0.0000005
        near = make_value(other)
        assert value.compare(near, 1e-6)
        assert near.compare(value, 1e-6)
        assert not value.compare(near, 0.0)

        other[component] = values[component] + 0.000002
        assert not value.compare(make_value(other), 1e-6)

    zeros = [0.0] * len(values)
    boundary = zeros.copy()
    boundary[-1] = 1e-6
    assert make_value(zeros).compare(make_value(boundary), epsilon=1e-6)


def test_direction_components():
    direction = f3d.Direction(1.0, 0.5, 0.25)
    assert (direction.x, direction.y, direction.z) == (1.0, 0.5, 0.25)


def test_transform2d_matrix():
    matrix = list(range(9))
    assert f3d.Transform2D(matrix).data == matrix
    with pytest.raises(RuntimeError):
        f3d.Transform2D(matrix[:-1])
