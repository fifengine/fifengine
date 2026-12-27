// SPDX-License-Identifier: LGPL-2.1-or-later
// SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

#ifndef SWIG_FIFE_VIEW_RENDERERS_BLOCKINGINFORENDERER_I
#define SWIG_FIFE_VIEW_RENDERERS_BLOCKINGINFORENDERER_I
%module fife
%{
#include "view/renderers/blockinginforenderer.h"
%}

namespace FIFE {
	class RenderBackend;

	class BlockingInfoRenderer: public RendererBase {
	public:
		virtual ~BlockingInfoRenderer();
		std::string getName();
		void setColor(uint8_t r, uint8_t g, uint8_t b);
		
		static BlockingInfoRenderer* getInstance(IRendererContainer* cnt);
		
	private:
		BlockingInfoRenderer(RenderBackend* renderbackend, int32_t position);
	};
}
#endif /* SWIG_FIFE_VIEW_RENDERERS_BLOCKINGINFORENDERER_I */
