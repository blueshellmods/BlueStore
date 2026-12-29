#pragma once
#include "../libs/chesto/src/Element.hpp"
#include "../libs/chesto/src/TextElement.hpp"
#include <functional>
#include <string>
#include <vector>

using namespace Chesto;

// BlueStore's see-through search keyboard
class GlassKeyboard : public Element
{
public:
	GlassKeyboard()
	{
		isAbsolute = true;
		width = 700;
		height = 260;
		for (char c : keys)
		{
			auto label = createNode<TextElement>(c == ' ' ? "space" : std::string(1, c).c_str(), 24, &white);
			labels.push_back(label);
		}
		updateSize();
	}

	void updateSize()
	{
		for (int i = 0; i < (int)keys.size(); i++)
		{
			int w, h;
			labels[i]->getTextureSize(&w, &h);
			labels[i]->position(keyX(i) + (keyW(i) - w) / 2, keyY(i) + (46 - h) / 2);
		}
	}

	void render(Element* parent)
	{
		if (hidden)
			return;

		auto r = getRenderer();
		CST_roundedBoxRGBA(r, x - 12, y - 12, x + width + 6, y + height + 6, 20, 0x0a, 0x18, 0x38, 0xd8);
		for (int i = 0; i < (int)keys.size(); i++)
		{
			int kx = x + keyX(i), ky = y + keyY(i);
			CST_roundedBoxRGBA(r, kx, ky, kx + keyW(i) - 6, ky + 46, 10, 0xff, 0xff, 0xff, i == selected ? 0x80 : 0x28);
			CST_roundedRectangleRGBA(r, kx, ky, kx + keyW(i) - 6, ky + 46, 10, 0xff, 0xff, 0xff, 0x50);
		}
		Element::render(parent);
	}

	bool process(InputEvents* event)
	{
		if (hidden)
			return false;

		int count = keys.size();
		if (event->isTouchDown())
		{
			for (int i = 0; i < count; i++)
				if (event->touchIn(x + keyX(i), y + keyY(i), keyW(i), 46))
				{
					selected = i;
					press();
					return true;
				}
		}
		else if (event->isKeyDown())
		{
			if (event->held(LEFT_BUTTON)) selected = (selected + count - 1) % count;
			else if (event->held(RIGHT_BUTTON)) selected = (selected + 1) % count;
			else if (event->held(UP_BUTTON)) selected = selected == count - 1 ? 30 : (selected + count - 10) % count;
			else if (event->held(DOWN_BUTTON)) selected = selected >= 30 ? count - 1 : selected + 10;
			else if (event->held(A_BUTTON)) press();
			else return false;
			return true;
		}
		return false;
	}

	void backspace()
	{
		if (!text.empty())
		{
			text.pop_back();
			changed();
		}
	}

	const std::string& getTextInput() { return text; }
	std::function<void()> typeAction;

private:
	// four rows of ten keys, then the space bar
	const std::string keys = "1234567890qwertyuiopasdfghjkl-zxcvbnm._ ";
	std::vector<TextElement*> labels;
	std::string text;
	int selected = 10;
	CST_Color white = { 0xff, 0xff, 0xff, 0xff };

	int keyX(int i) { return i == (int)keys.size() - 1 ? 0 : (i % 10) * (width / 10); }
	int keyY(int i) { return i == (int)keys.size() - 1 ? 4 * 52 : (i / 10) * 52; }
	int keyW(int i) { return i == (int)keys.size() - 1 ? width : width / 10; }

	void press()
	{
		text += keys[selected];
		changed();
	}

	void changed()
	{
		needsRedraw = true;
		if (typeAction) typeAction();
	}
};
