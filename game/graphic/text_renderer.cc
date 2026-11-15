#include "text_renderer.hh"

#include <pango/pangocairo.h>
#include <algorithm>
#include <memory>
#include <string_view>

namespace {
	PangoAlignment parseAlignment(std::string const& fontalign) {
		if (fontalign == "start") return PANGO_ALIGN_LEFT;
		if (fontalign == "center" || fontalign == "middle") return PANGO_ALIGN_CENTER;
		if (fontalign == "end") return PANGO_ALIGN_RIGHT;
		throw std::logic_error("Unknown font alignment '" + fontalign + "'");
	}

	PangoWeight parseWeight(std::string const& fontweight) {
		if (fontweight == "normal") return PANGO_WEIGHT_NORMAL;
		if (fontweight == "bold") return PANGO_WEIGHT_BOLD;
		if (fontweight == "bolder") return PANGO_WEIGHT_ULTRABOLD;
		throw std::logic_error("Unknown font weight '" + fontweight + "'");
	}

	PangoStyle parseStyle(std::string const& fontstyle) {
		if (fontstyle == "normal") return PANGO_STYLE_NORMAL;
		if (fontstyle == "italic") return PANGO_STYLE_ITALIC;
		if (fontstyle == "oblique") return PANGO_STYLE_OBLIQUE;
		throw std::logic_error("Unknown font style '" + fontstyle + "'");
	}

	void alignFactor(float& factor) {
		factor *= 1.0f;  // HACK to improve text quality without affecting compatibility with old versions
	}
}


/**
  * \brief   Split the given text about the given token, populating the extents array with substring positions
  *
  * \returns The number of extents found
  */
size_t TextRenderer::tokenSplitter( const std::string &text, char token, std::array<TextExtent,MAX_COLUMNS> &extents )
{
    size_t extentCount = 0;
    size_t tokenStart = 0;
    size_t tokenEnd;

    // Iterate through the text, finding tokens
    while ((tokenEnd = text.find(token, tokenStart)) != std::string::npos) {
        if (tokenStart != tokenEnd) {  // Avoid empty tokens
            extents[extentCount] = { tokenStart, tokenEnd-tokenStart };
            extentCount += 1;
        }
        tokenStart = tokenEnd + 1;
        if ( extentCount == MAX_COLUMNS )
            break;  // exhausted extents array
    }
    if (tokenStart < text.size() && extentCount < MAX_COLUMNS)
    {
        extents[extentCount] = { tokenStart, text.size()-tokenStart };
        extentCount += 1;
    }

    return extentCount;
}


/**
  * \details   Given a block of text, which possibly contains newlines, and _some_ tab-separated columns,
  *            measure the width of each column in pixels.  Iterate over each line, determining the
  *            width of each column, and keep track of the maximum width seen for each column.  
  *
  * \note      Since typically we have a mix of single items lines and multi-item lines, we only 
  *            consider lines with tab-delimiters for measuring column widths.
  *
  * \param text    The text to measure
  * \param style   The style to use for measuring
  * \param m_LOD       The quality multiplier, typically doubles bitmap size
  * \param columns An array, into which we pack the maximum column widths
  *
  * \returns   The maximum number of columns over every line
  */
size_t TextRenderer::measureColumns(const std::string& text, const TextStyle& style, float m_LOD, std::array<float,MAX_COLUMNS>& columnWidths)
{
    std::array<TextExtent,MAX_COLUMNS> lines;   // positions of substrings in text
    std::array<TextExtent,MAX_COLUMNS> columns;

    std::string line, colText;
    line.reserve(256);   
    colText.reserve(128);
    std::fill(columnWidths.begin(), columnWidths.end(), 0.0f);

    size_t maxCols = 0;         // maximum count of columns in any line

    // Loop through the text, finding lines, and then columns in those lines.
    size_t lineCount = tokenSplitter(text, '\n', lines);  // split text into lines
    for (size_t i=0; i<lineCount; i++)
    {
        size_t lineStart = lines[i].first;
        size_t lineLength = lines[i].second;
        line = text.substr(lineStart, lineLength);

        // We're only interested in lines with multiple columns
        if (strchr(line.c_str(), '\t') != nullptr)
        {
            size_t colCount = tokenSplitter(line, '\t', columns);  // split line into column
            for (size_t j=0; j<colCount; j++)
            {
                size_t colStart = columns[j].first;
                size_t colLength = columns[j].second;
                colText = line.substr(colStart, colLength);

				// Measure this column's text width in pixels, keep the maximum width
				auto size = measure(colText, style, m_LOD);
                float factoredSize = m_LOD * size.getWidth(); // multiply by m_LOD, as bitmap size is m_LOD-times bigger
                columnWidths[j] = std::max(factoredSize, columnWidths[j]);
			}
			maxCols = std::max(maxCols, colCount);
        }
    }

    return maxCols;
}


OpenGLText TextRenderer::render(std::string const& text, TextStyle const& style, float m_LOD) {
	alignFactor(m_LOD);

	// Setup a dummy cairo surface
	float cairoScale = Window::hiDPIScale() * m_LOD;

	std::shared_ptr<cairo_surface_t> measureSurface(
	  cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1),
	  cairo_surface_destroy
	);

	cairo_surface_set_device_scale(measureSurface.get(), cairoScale, cairoScale);

	std::shared_ptr<cairo_t> measureCt(
	  cairo_create(measureSurface.get()),
	  cairo_destroy
	);
	
	std::shared_ptr<PangoLayout> layout(
	  pango_cairo_create_layout(measureCt.get()),
	  g_object_unref
	);

	// Setup font settings
	auto alignment = parseAlignment(style.fontalign);
	std::shared_ptr<PangoFontDescription> desc(pango_font_description_new(), pango_font_description_free);
	pango_font_description_set_weight(desc.get(), parseWeight(style.fontweight));
	pango_font_description_set_style(desc.get(), parseStyle(style.fontstyle));
	pango_font_description_set_family(desc.get(), style.fontfamily.c_str());
	pango_font_description_set_absolute_size(desc.get(), style.fontsize * PANGO_SCALE);

	auto border = style.stroke_width;
// 	* cairoScale;
	// Setup Pango context and layout
	
	pango_layout_set_alignment(layout.get(), alignment);
	pango_layout_set_font_description(layout.get(), desc.get());

	// IFF the text has columns (like the historical hiscores table) nicely format the columns
	std::array<float,MAX_COLUMNS> colWidths;
	bool hasColumns = (strchr(text.c_str(),'\t') != nullptr);
	if (hasColumns)
	{
		size_t numTabs = measureColumns(text, style, m_LOD, colWidths);
		// Pango defines tab-stops only for extra columns, so the first tab-stop is the pixel location of the second column. 
		// There is no concept of a first-column tab-stop (or justification)
		float position = 0.0f;
		const float SPACER = TextRenderer().measure("WWWW", style, m_LOD).getWidth();  // Can't be a constant, needs to match font & screen DPI, etc.
		PangoTabArray *tabArray = pango_tab_array_new(static_cast<int>(numTabs), TRUE);  // positions in pixels
		for (size_t i=0; i<numTabs; i++) {
			position += colWidths[i] + SPACER;
			pango_tab_array_set_tab(tabArray, static_cast<int>(i), PANGO_TAB_LEFT, static_cast<int>(position+0.5f));
		}
		pango_layout_set_tabs(layout.get(), tabArray);
		pango_tab_array_free(tabArray);
	}

	pango_layout_set_text(layout.get(), text.c_str(), -1);  // Measuring changes the layout text, set it finally

	// Compute text extents
	std::string logMsg{fmt::format("TextRenderer::render(std::string, TextStyle, float) -- text: {}", text)};
	int intWidth, intHeight;
	{
		pango_layout_get_pixel_size(layout.get(), &intWidth, &intHeight);

		fmt::format_to(std::back_inserter(logMsg), "\n{3}Pango Layout, width: {0}, height: {1}, border: {2:.4f}", intWidth, intHeight, border, SpdLogger::newLineDec);

		// Add twice half a border for margins
		intWidth = static_cast<int>(std::ceil(static_cast<float>(intWidth) + border));
		intHeight = static_cast<int>(std::ceil(static_cast<float>(intHeight) + border));
	}
	std::size_t strLength{text.length()};
	if (strLength < 4) strLength = 3;
	std::string layout_file{fmt::format("/Users/Koji/performous/pango_layout_{}.txt", std::string_view(text).substr(strLength - 3))};
	gboolean err = pango_layout_write_to_file(layout.get(), PangoLayoutSerializeFlags(PANGO_LAYOUT_SERIALIZE_CONTEXT | PANGO_LAYOUT_SERIALIZE_OUTPUT), layout_file.c_str(), nullptr);
	SpdLogger::warn(LogSystem::TEXT, "pango_layout_write_to_file returned: {}", std::string{err == TRUE ? "TRUE" : "FALSE"});
	// Create Cairo surface and drawing context
	std::shared_ptr<cairo_surface_t> renderSurface(
	  cairo_surface_create_similar(measureSurface.get(), CAIRO_CONTENT_COLOR_ALPHA, intWidth, intHeight),
	  cairo_surface_destroy
	);
	std::shared_ptr<cairo_t> dc(cairo_create(renderSurface.get()), cairo_destroy);
	
	// Keep things sharp and fast, we scale with OpenGL anyway...
	cairo_set_antialias(dc.get(), CAIRO_ANTIALIAS_FAST);
	cairo_push_group_with_content(dc.get(), CAIRO_CONTENT_COLOR_ALPHA);
	cairo_set_operator(dc.get(),CAIRO_OPERATOR_SOURCE);
	// Add Pango line and path to proper position on the DC
	cairo_move_to(dc.get(), 0.5f * border, 0.5f * border);  // Margins needed for border stroke to fit in
	pango_cairo_update_layout(dc.get(), layout.get());
	pango_cairo_layout_path(dc.get(), layout.get());
	// Render text
	if (style.fill_col.a > 0.0f) {
		cairo_set_source_rgba(dc.get(), style.fill_col.r, style.fill_col.g, style.fill_col.b, style.fill_col.a);
		cairo_fill_preserve(dc.get());
	}
	// Render text border
	if (style.stroke_col.a > 0.0f) {
		// Use proper line-joins and caps.
		cairo_set_line_join (dc.get(), style.LineJoin());
		cairo_set_line_cap (dc.get(), style.LineCap());
		cairo_set_line_join (dc.get(), style.LineJoin());
		cairo_set_miter_limit(dc.get(), style.stroke_miterlimit);
		cairo_set_line_width(dc.get(), style.stroke_width); // Cairo takes care of scaling;
		cairo_set_source_rgba(dc.get(), style.stroke_col.r, style.stroke_col.g, style.stroke_col.b, style.stroke_col.a);
		cairo_stroke(dc.get());
	}
	cairo_pop_group_to_source(dc.get());
	cairo_set_operator(dc.get(),CAIRO_OPERATOR_OVER);
	cairo_paint (dc.get());
	// Load into m_texture (OpenGL texture)
	Bitmap bitmap(cairo_image_surface_get_data(renderSurface.get()));
	bitmap.fmt = pix::Format::INT_ARGB;
	bitmap.linearPremul = true;
	auto bitmapWidth = static_cast<unsigned>(cairo_image_surface_get_width(renderSurface.get()));
	auto bitmapHeight = static_cast<unsigned>(cairo_image_surface_get_height(renderSurface.get()));
	double measureScale;
	double renderScale;
	cairo_surface_get_device_scale(measureSurface.get(), &measureScale, nullptr);
	cairo_surface_get_device_scale(renderSurface.get(), &renderScale, nullptr);
	fmt::format_to(std::back_inserter(logMsg), "\n{4}Cairo surface, width: {0}, height: {1}, measure scale: {2:.4f}, render scale: {3:.4f}", bitmapWidth, bitmapHeight, measureScale, renderScale, SpdLogger::newLineDec);
	SpdLogger::warn(LogSystem::TEXT, "{}", logMsg);
	bitmap.resize(bitmapWidth, bitmapHeight);
	auto texture = std::make_unique<Texture>();
	texture->load(bitmap, true);

	// We don't want text quality multiplier m_LOD to affect rendering size...
	return OpenGLText(text, texture, static_cast<float>(intWidth), static_cast<float>(intHeight));
// 	return OpenGLText(text, texture, static_cast<float>(intWidth) / cairoScale, static_cast<float>(intHeight) / cairoScale);
}

Size TextRenderer::measure(const std::string& text, const TextStyle& style, float m_LOD) {
	alignFactor(m_LOD);

	// Setup a dummy cairo surface
	float cairoScale = Window::hiDPIScale() * m_LOD;

	std::shared_ptr<cairo_surface_t> measureSurface(
	  cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1),
	  cairo_surface_destroy
	);

	cairo_surface_set_device_scale(measureSurface.get(), cairoScale, cairoScale);
	

	std::shared_ptr<cairo_t> measureCt(
	  cairo_create(measureSurface.get()),
	  cairo_destroy
	);
	
	std::shared_ptr<PangoLayout> layout(
	  pango_cairo_create_layout(measureCt.get()),
	  g_object_unref
	);

	// Setup font settings
	auto alignment = parseAlignment(style.fontalign);
	std::shared_ptr<PangoFontDescription> desc(pango_font_description_new(), pango_font_description_free);
	pango_font_description_set_weight(desc.get(), parseWeight(style.fontweight));
	pango_font_description_set_style(desc.get(), parseStyle(style.fontstyle));
	pango_font_description_set_family(desc.get(), style.fontfamily.c_str());
	pango_font_description_set_absolute_size(desc.get(), style.fontsize * PANGO_SCALE);

	auto border = style.stroke_width;
// 	* cairoScale;
	// Setup Pango context and layout
	
	pango_layout_set_alignment(layout.get(), alignment);
	pango_layout_set_font_description(layout.get(), desc.get());

	std::shared_ptr<cairo_t> dc(cairo_create(measureSurface.get()), cairo_destroy);
	
	// Keep things sharp and fast, we scale with OpenGL anyway...
	cairo_set_antialias(dc.get(), CAIRO_ANTIALIAS_FAST);

	cairo_set_line_join (dc.get(), style.LineJoin());
	cairo_set_line_cap (dc.get(), style.LineCap());
	cairo_set_line_join (dc.get(), style.LineJoin());
	cairo_set_miter_limit(dc.get(), style.stroke_miterlimit);
	cairo_set_line_width(dc.get(), style.stroke_width); // Cairo takes care of scaling;

	pango_cairo_update_layout(dc.get(), layout.get());
	pango_layout_set_text(layout.get(), text.c_str(), -1);

	// Compute text extents
	PangoRectangle rec;
	pango_layout_get_pixel_extents(layout.get(), nullptr, &rec);
	auto width = static_cast<float>(rec.width);
	auto height = static_cast<float>(rec.height);

	// Add twice half a border for margins
	width = std::ceil(width + border);
	height = std::ceil(height + border);

	// We don't want text quality multiplier m_LOD to affect rendering size...
	SpdLogger::notice(LogSystem::TEXT, "TextRendereer::measure(), text: {}, width: {:.4f}, height: {:.4f}, cairoScale: {:.4f}", text, width, height, cairoScale);
	return {width, height};
}

