// jb7572_2026-09-21: Unified Screensaver Component Renderer
// Renders the configured screensaver (Tux & Butterfly, Matrix Cyber Rain, 3D Starfield Warp, Retro OS Logos, Cyber Aurora Clock, or OLED Blank)

import React from 'react';
import { TuxChaseCanvas, SceneryTheme, ToolSelectionMode } from './TuxChaseCanvas';
import { MatrixRainCanvas, MatrixPalette } from './MatrixRainCanvas';
import { StarfieldWarpCanvas, StarfieldNebula } from './StarfieldWarpCanvas';
import { RetroFlyingLogosCanvas } from './RetroFlyingLogosCanvas';
import { CyberAuroraClockCanvas } from './CyberAuroraClockCanvas';
import { BlankScreensaverCanvas } from './BlankScreensaverCanvas';

export type ScreensaverId =
  | 'tux-butterfly'
  | 'matrix-rain'
  | 'starfield-warp'
  | 'retro-flying-logos'
  | 'cyber-aurora'
  | 'blank-black';

export interface UnifiedScreensaverConfig {
  id: ScreensaverId;
  soundEnabled?: boolean;
  // Tux specific
  tuxScenery?: SceneryTheme;
  tuxToolMode?: ToolSelectionMode;
  tuxSpeed?: number;
  tuxButterflyCount?: number;
  // Matrix specific
  matrixPalette?: MatrixPalette;
  matrixSpeed?: number;
  matrixDensity?: number;
  // Starfield specific
  starfieldNebula?: StarfieldNebula;
  starfieldSpeed?: number;
  starfieldCount?: number;
  // Retro logos specific
  retroLogoCount?: number;
  retroSpeed?: number;
}

interface UnifiedScreensaverRendererProps {
  config: UnifiedScreensaverConfig;
  interactive?: boolean;
  onTuxStatsUpdate?: (stats: { catches: number; swats: number; netScoops: number; currentTool: string }) => void;
  className?: string;
}

export const UnifiedScreensaverRenderer: React.FC<UnifiedScreensaverRendererProps> = ({
  config,
  interactive = true,
  onTuxStatsUpdate,
  className = ''
}) => {
  switch (config.id) {
    case 'tux-butterfly':
      return (
        <TuxChaseCanvas
          scenery={config.tuxScenery || 'bliss'}
          toolMode={config.tuxToolMode || 'auto'}
          speedMultiplier={config.tuxSpeed || 1.0}
          butterflyCount={config.tuxButterflyCount || 1}
          soundEnabled={config.soundEnabled ?? true}
          interactive={interactive}
          onStatsUpdate={onTuxStatsUpdate}
          className={className}
        />
      );

    case 'matrix-rain':
      return (
        <MatrixRainCanvas
          palette={config.matrixPalette || 'matrix-green'}
          speedMultiplier={config.matrixSpeed || 1.0}
          density={config.matrixDensity || 1.0}
          className={className}
        />
      );

    case 'starfield-warp':
      return (
        <StarfieldWarpCanvas
          nebula={config.starfieldNebula || 'deep-cosmos'}
          warpSpeed={config.starfieldSpeed || 1.0}
          starCount={config.starfieldCount || 600}
          className={className}
        />
      );

    case 'retro-flying-logos':
      return (
        <RetroFlyingLogosCanvas
          logoCount={config.retroLogoCount || 6}
          speedMultiplier={config.retroSpeed || 1.0}
          className={className}
        />
      );

    case 'cyber-aurora':
      return <CyberAuroraClockCanvas className={className} />;

    case 'blank-black':
    default:
      return <BlankScreensaverCanvas showHint={interactive} className={className} />;
  }
};
