#pragma once

#include "mguiInteractable.h"

#include <string>
#include <vector>

namespace mgui
{
	namespace Components
	{
		class RadioGroup;

		class RadioButton : public Interactable
		{
		private:
			class TextLabel* _label;
			RadioGroup* _group;
			bool _checked;
			uint16_t _boxSize;
			EventCallback _onChanged;

			void Reseat();
			void OnClickInternal(MouseEvent* e);

		public:
			RadioButton(uint16_t boxSize, const std::string& label, const std::string& fontName);
			~RadioButton();

			void SetGroup(RadioGroup* group);
			RadioGroup* GetGroup() const;

			void SetChecked(bool checked, bool notify = true);
			bool IsChecked() const;

			void SetText(const std::string& text);
			std::string GetText() const;

			void RegisterCallback_OnChanged(EventCallback function);

			void Render(ImgRGB* layer, float timeStamp) override;
		};

		// Exclusive selection among owned RadioButtons (vertical stack).
		class RadioGroup : public Component
		{
		private:
			std::vector<RadioButton*> _buttons;
			std::string _fontName;
			uint16_t _boxSize;
			int _selected;
			EventCallback _onChanged;

			void RebuildLayout();
			void NotifyChanged();

		public:
			RadioGroup(const std::string& fontName, uint16_t boxSize = 18);
			~RadioGroup();

			RadioButton* AddOption(const std::string& label);
			void Clear();

			void Select(int index, bool notify = true);
			void Select(RadioButton* button, bool notify = true);
			int GetSelectedIndex() const;
			RadioButton* GetSelected() const;

			void RegisterCallback_OnChanged(EventCallback function);
		};
	}
}
