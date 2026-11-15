#include "dialog.hh"
#include "graphic/text_renderer.hh"

Dialog::Dialog(std::string const& text) :
	m_text(text),
	m_dialog(findFile("warning.svg")),
	m_svgText(findFile("dialog_txt.svg"), config["graphic/text_lod"].f())
	{
		m_dialog.dimensions.screenTop(-0.07f);
		m_animationVal.setValue(1.0);
		m_state = State::SLIDEIN;
	}

void Dialog::draw(Window& window) {
	float verticaloffset = 1.0;
	switch(m_state) {
	case State::IDLE:
		verticaloffset = 0.0;
		if(almostEqual(m_animationVal.get(), 0.0)) {
			m_state = State::SLIDEOUT;
			m_animationVal.setValue(1.0);
		}
		break;
		case State::SLIDEIN :
		verticaloffset = static_cast<float>(1.0 - 1.0 * (1.0-m_animationVal.get())); //TODO animate dialog
		if(almostEqual(m_animationVal.get(), 0.0)) {
			m_state = State::IDLE;
			m_animationVal.setValue(6.0);
		}
		break;
		case State::SLIDEOUT:
			verticaloffset = static_cast<float>(1.0 - 1.0 * m_animationVal.get());
		break;
	}

	// m_svgText.dimensions.right(0.45f).screenTop(0.08f - 0.07f + 0.077f - verticaloffset);
// 	m_svgText.draw(window, m_text);
	SpdLogger::warn(LogSystem::TEXT, "dialog.cc PRE-DRAW -- m_svgText, text: {}, getWidth(): {:.4f}, getHeight(): {:.4f}, verticaloffset: {}, dimensions: {}", m_text, m_svgText.getWidth(), m_svgText.getHeight(), verticaloffset, m_svgText.dimensions);

	m_svgText.measure(m_text, true);
	SpdLogger::warn(LogSystem::TEXT, "dialog.cc AFTER MEASURE -- m_svgText, text: {}, getWidth(): {:.4f}, getHeight(): {:.4f}, verticaloffset: {}, dimensions: {}", m_text, m_svgText.getWidth(), m_svgText.getHeight(), verticaloffset, m_svgText.dimensions);

// 	m_svgText.dimensions.left(1.0f).top(1.0f).fixedHeight(m_svgText.getHeight());
// 	Size textSize = m_svgText.measure(©);
// 	SpdLogger::warn(LogSystem::TEXT, "dialog.cc before -- m_svgText, text: {}, getWidth(): {:.4f}, getHeight(): {:.4f}, verticaloffset: {}, dimensions: {}", m_text, m_svgText.getWidth(), m_svgText.getHeight(), verticaloffset, m_svgText.dimensions);
	// m_dialog.dimensions.fixedHeight(0.105f).right(0.5f).screenTop(-0.07f + 0.077f - verticaloffset);

	m_dialog.dimensions.screenRight(-0.1f).screenTop(YScreenPos(0.087f) - verticaloffset).stretch(m_svgText.getWidth() + 0.0625f, YScreenPos(m_svgText.getHeight()) + 0.0625f);
	m_dialog.draw(window);
	
	SpdLogger::warn(LogSystem::TEXT, "dialog.cc DURING -- m_svgText, text: {}, getWidth(): {:.4f}, getHeight(): {:.4f}, verticaloffset: {}, dimensions: {}", m_text, m_svgText.getWidth(), m_svgText.getHeight(), verticaloffset, m_svgText.dimensions);
	SpdLogger::warn(LogSystem::TEXT, "dialog.cc DURING -- dialog, dimensions: {}", m_dialog.dimensions);
// 	m_svgText.dimensions.middle().center().stretch(m_svgText.getWidth(), YScreenPos(m_svgText.getHeight()));
// 	.stretch(m_svgText.getWidth(), YScreenPos(m_svgText.getHeight()));

	m_svgText.dimensions.middle(m_dialog.dimensions.xc() + 0.0675f).center(m_dialog.dimensions.yc() + 0.00391f);
	m_svgText.draw(window, m_text);

	SpdLogger::warn(LogSystem::TEXT, "dialog.cc AFTER -- dialog, dimensions: {}", m_dialog.dimensions);
	SpdLogger::warn(LogSystem::TEXT, "dialog.cc AFTER -- m_svgText, text: {}, getWidth(): {:.4f}, getHeight(): {:.4f}, verticaloffset: {}, dimensions: {}", m_text, m_svgText.getWidth(), m_svgText.getHeight(), verticaloffset, m_svgText.dimensions);

// m_svgText.dimensions.middle(m_dialog.dimensions.xc()).center(m_dialog.dimensions.yc());
	SpdLogger::warn(LogSystem::TEXT, "dialog.cc -- m_dialog.dimensions: {1}\n\n{2}m_svgText.dimensions: {0}", m_svgText.dimensions, m_dialog.dimensions, SpdLogger::newLineDec);
}
