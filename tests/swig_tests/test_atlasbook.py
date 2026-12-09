from fife import fife


def test_atlasblock_keeps_legacy_fields_and_adds_content():
    block = fife.AtlasBlock(fife.Rect(2, 3, 4, 5), 0)
    assert (block.left, block.top, block.right, block.bottom) == (2, 3, 6, 8)
    assert block.getContentRect().x == 2
    assert block.getContentRect().y == 3
    assert block.getContentWidth() == 4
    assert block.getContentHeight() == 5
    block.left = 7
    assert block.left == 7
