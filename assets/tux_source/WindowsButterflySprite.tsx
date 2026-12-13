import React from 'react';

export interface WindowsButterflySpriteProps {
  flapPhase?: number;
  angle?: number;
  scale?: number;
  isDodging?: boolean;
}

export const WindowsButterflySprite: React.FC<WindowsButterflySpriteProps> = ({
  flapPhase = 0,
  angle = 0,
  scale = 1.0,
  isDodging = false,
}) => {
  const flapScaleX = Math.cos(flapPhase * 2 * Math.PI) * 0.7 + 0.3;

  return (
    <div
      className="relative select-none pointer-events-none"
      style={{
        width: 38 * scale,
        height: 38 * scale,
        transform: `rotate(${angle}deg)`,
      }}
    >
      <svg
        viewBox="0 0 40 40"
        className={`w-full h-full overflow-visible drop-shadow-md ${isDodging ? 'animate-spin' : ''}`}
      >
        {/* Left Wing (Red & Blue) */}
        <g style={{ transform: `scaleX(${flapScaleX})`, transformOrigin: '20px center' }}>
          <rect x="6" y="6" width="12" height="12" rx="2" fill="#f25022" className="drop-shadow-sm" />
          <rect x="6" y="22" width="12" height="12" rx="2" fill="#00a4ef" className="drop-shadow-sm" />
        </g>

        {/* Right Wing (Green & Yellow) */}
        <g style={{ transform: `scaleX(${flapScaleX})`, transformOrigin: '20px center' }}>
          <rect x="22" y="6" width="12" height="12" rx="2" fill="#7fba00" className="drop-shadow-sm" />
          <rect x="22" y="22" width="12" height="12" rx="2" fill="#ffb900" className="drop-shadow-sm" />
        </g>

        {/* Antennae */}
        <path d="M 18 8 Q 14 2 12 3" stroke="#ffffff" strokeWidth="1.5" strokeLinecap="round" fill="none" opacity="0.8" />
        <path d="M 22 8 Q 26 2 28 3" stroke="#ffffff" strokeWidth="1.5" strokeLinecap="round" fill="none" opacity="0.8" />
      </svg>
    </div>
  );
};
